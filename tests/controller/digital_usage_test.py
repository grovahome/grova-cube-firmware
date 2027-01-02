import copy
from concurrent.futures import ThreadPoolExecutor
import json
import sqlite3
import subprocess
import sys
import tempfile
from threading import Barrier
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from estimate_digital_usage import STATUS_MAX_BODY, estimate, read_status


from estimate_variable_usage import estimate as estimate_variable
from calibrate_variable_usage import calibrate


class CalibrationTest(unittest.TestCase):
    def window(self, start, duty, seconds, measured, unit="Wh", boot="ab" * 8):
        ticks = [(start + offset * 1000) % 2**32 for offset in range(0, seconds + 1, 30)]
        identity = {"cube_id": "grova-core-001122AABBCC", "boot_session_id": boot}
        history = {"capture": identity, "interval_s": 30, "volatile": True,
                   "samples": [{"uptime_ms": t} for t in ticks],
                   "series": [{"source": "FAN1", "kind": "output", "signal": "actuation.percent",
                               "unit": "%", "values": [duty] * len(ticks)}]}
        meter = {**identity, "port": "FAN1", "unit": unit, "start_reading": 1, "end_reading": 1 + measured,
                 "start_uptime_ms": ticks[0], "end_uptime_ms": ticks[-1]}
        return history, meter

    def test_estimate_calibration_and_holdout_enforce_minimum_capture_spacing(self):
        first = self.window(2**32 - 20000, 0, 30, 0, "mL")
        second = self.window(10000, 100, 30, 30, "mL")
        windows = [first, second]
        curve = calibrate(windows, "FAN1", "mL")
        self.assertTrue(estimate_variable(first[0], curve, first[1])["meter_comparison"]["coverage_complete"])
        first[0]["samples"][-1]["uptime_ms"] -= 1
        first[1]["end_uptime_ms"] -= 1
        with self.assertRaisesRegex(ValueError, "less than 30 seconds"):
            estimate_variable(first[0], curve, first[1])
        with self.assertRaisesRegex(ValueError, "less than 30 seconds"):
            calibrate(windows, "FAN1", "mL")
        with self.assertRaisesRegex(ValueError, "less than 30 seconds"):
            calibrate([self.window(50000, 0, 30, 0, "mL"), second], "FAN1", "mL", holdout=first)

    def test_cli_weighted_calibration_and_independent_meter(self):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            windows = [self.window(2**32 - 30000, 0, 60, 0), self.window(30000, 100, 30, .25),
                       self.window(60000, 100, 60, 1.25)]
            holdout = self.window(120000, 50, 60, .51)
            args = [sys.executable, str(ROOT / "tools/calibrate_variable_usage.py"), "--port", "FAN1", "--unit", "Wh"]
            for i, pair in enumerate([*windows, holdout]):
                paths = [directory / f"{name}-{i}.json" for name in ("history", "meter")]
                for path, document in zip(paths, pair):
                    path.write_text(json.dumps(document), encoding="utf-8")
                if i < len(windows):
                    args.extend(["--window", *paths])
            result = subprocess.run(args, capture_output=True, check=True)
            curve = directory / "curve.json"
            curve.write_bytes(result.stdout)
            self.assertEqual(json.loads(result.stdout)["points"], [[0, 0], [100, 60]])
            result = subprocess.run([sys.executable, str(ROOT / "tools/estimate_variable_usage.py"),
                                     paths[0], curve, "--meter", paths[1]], capture_output=True, check=True)
            report = json.loads(result.stdout)
            self.assertEqual(report["estimated_energy_wh"], .5)
            self.assertAlmostEqual(report["meter_comparison"]["estimated_minus_measured"], -.01)
            verified = json.loads(subprocess.check_output([*args, "--holdout", *paths]))
            self.assertEqual(verified["curve"], json.loads(curve.read_bytes()))
            self.assertEqual(verified["calibration"], {"meter_unit": "Wh", "rate_unit": "W", "commands": [
                {"command_percent": 0, "windows": 1, "measured_amount": 0, "duration_ms": 60000,
                 "min_window_rate": 0, "max_window_rate": 0},
                {"command_percent": 100, "windows": 2, "measured_amount": 1.5, "duration_ms": 90000,
                 "min_window_rate": 30, "max_window_rate": 75}]})
            self.assertEqual(verified["holdout"]["meter_comparison"], report["meter_comparison"])
            self.assertEqual(verified["holdout"]["start_uptime_ms"], 120000)
            reused = subprocess.run([*args, "--holdout", directory / "history-0.json", directory / "meter-0.json"],
                                    capture_output=True)
            self.assertNotEqual(reused.returncode, 0)
            self.assertEqual(reused.stdout, b"")
            self.assertIn(b"Overlapping", reused.stderr)

    def test_holdout_matches_the_core_and_is_disjoint_across_uptime_wrap(self):
        training = [self.window(2**32 - 30000, 20, 60, 60, "mL"), self.window(30000, 80, 30, 90, "mL")]
        for start in (2**32 - 60000, 2**32 - 10000, 0, 30000):
            with self.subTest(start=start), self.assertRaisesRegex(ValueError, "Overlapping"):
                calibrate(training, "FAN1", "mL", holdout=self.window(start, 50, 60, 120, "mL"))
        for start, boot in ((60000, "ab" * 8), (0, "cd" * 8)):
            checked = calibrate(training, "FAN1", "mL", holdout=self.window(start, 50, 60, 120, "mL", boot))
            self.assertEqual(checked["holdout"]["estimated_volume_ml"], 120)
            self.assertEqual(checked["calibration"]["rate_unit"], "mL/s")
            self.assertEqual([row["min_window_rate"] for row in checked["calibration"]["commands"]], [1, 3])
            self.assertEqual(checked["holdout"]["boot_session_id"], boot)
        history, meter = self.window(60000, 50, 60, 120, "mL")
        for commands in ([None, 50, 50], [50, 90, 50]):
            history["series"][0]["values"] = commands
            with self.assertRaisesRegex(ValueError, "coverage"):
                calibrate(training, "FAN1", "mL", holdout=(history, meter))
        history["capture"]["cube_id"] = meter["cube_id"] = "grova-core-001122AABBCD"
        with self.assertRaisesRegex(ValueError, "identity"):
            calibrate(training, "FAN1", "mL", holdout=(history, meter))

    def test_flow_units_and_restarted_controller(self):
        windows = [self.window(0, 20, 30, 60, "mL"), self.window(0, 80, 60, 360, "mL", "cd" * 8)]
        curve = calibrate(windows, "FAN1", "mL")
        self.assertEqual(curve["points"], [[20, 2], [80, 6]])
        self.assertEqual(curve["rate_unit"], "mL/s")
        self.assertEqual(curve["cube_id"], windows[0][1]["cube_id"])
        history, meter = self.window(90000, 50, 30, 120, "mL")
        self.assertEqual(estimate_variable(history, curve, meter)["meter_comparison"]["estimated_minus_measured"], 0)

    def test_optional_meter_review_and_evidence_bound_acknowledgement(self):
        history, meter = self.window(0, 20, 30, 30, "mL")
        curve = {"port": "FAN1", "rate_unit": "mL/s", "points": [[0, 2], [100, 2]]}
        def review(tolerance=2, ack=None):
            return estimate_variable(history, curve, meter, review_tolerance=tolerance, acknowledge=ack)["meter_review"]
        self.assertNotIn("meter_review", estimate_variable(history, curve, meter))
        finding = review()
        self.assertEqual(finding["status"], "review_requested")
        self.assertEqual(finding["unit"], "mL")
        ack = finding["id"]
        self.assertEqual(review(ack=ack)["status"], "acknowledged")
        self.assertEqual(review(30)["status"], "within_tolerance")
        with self.assertRaises(ValueError):
            review(3, ack)
        for field, value in (("start_reading", 0), ("end_reading", 32)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                estimate_variable(history, curve, {**meter, field: value}, review_tolerance=2, acknowledge=ack)
        with self.assertRaises(ValueError):
            estimate_variable(history, {**curve, "points": [[0, 2], [80, 2]]}, meter,
                              review_tolerance=2, acknowledge=ack)
        history["series"][0]["values"][0] = 21  # Same estimate with different command evidence.
        with self.assertRaises(ValueError):
            review(ack=ack)
        history["series"][0]["values"][0] = None
        self.assertEqual(review()["status"], "incomplete_coverage")
        with self.assertRaises(ValueError):
            review(ack=ack)
        for tolerance in (-1, float("nan"), float("inf")):
            with self.assertRaises(ValueError):
                review(tolerance)
        with self.assertRaises(ValueError):
            estimate_variable(history, curve, review_tolerance=1)

    def test_cumulative_origin_cannot_expand_review_tolerance(self):
        history, meter = self.window(0, 50, 60, 0)
        curve = {"port": "FAN1", "rate_unit": "W", "points": [[0, 0], [100, 60]]}
        for origin in (0.0, 1e16, 1e30):
            with self.subTest(origin=origin):
                pair = dict(meter, start_reading=origin, end_reading=origin)
                result = estimate_variable(history, curve, pair, review_tolerance=.01)
                self.assertEqual(result["meter_comparison"]["estimated_minus_measured"], .5)
                self.assertEqual(result["meter_review"]["status"], "review_requested")
        # Subtract the decimal readings before applying the interval tolerance.
        pair = dict(meter, start_reading=1000000000000.0, end_reading=1000000000000.51)
        result = estimate_variable(history, curve, pair, review_tolerance=.01)
        self.assertEqual(result["meter_comparison"]["measured"], .51)
        self.assertEqual(result["meter_review"]["status"], "within_tolerance")
        pair.update(start_reading=10**18-1, end_reading=1e18)
        self.assertEqual(estimate_variable(history, curve, pair)["meter_comparison"]["measured"], 1)

    def test_meter_review_cli_preserves_inputs_and_handles_decimal_boundary(self):
        history, meter = self.window(0, 50, 60, .51)
        curve = {"port": "FAN1", "rate_unit": "W", "points": [[0, 0], [100, 60]]}
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            paths = [directory / name for name in ("history.json", "curve.json", "meter.json")]
            originals = [json.dumps(document).encode() for document in (history, curve, meter)]
            for path, data in zip(paths, originals):
                path.write_bytes(data)
            cmd = [sys.executable, str(ROOT / "tools/estimate_variable_usage.py"), *paths[:2], "--meter", paths[2]]
            def run(*args):
                return subprocess.run([*cmd, *args], capture_output=True)
            self.assertEqual(json.loads(run("--review-tolerance", ".01").stdout)["meter_review"]["status"],
                             "within_tolerance")
            args = ["--review-tolerance", ".005"]
            result = json.loads(run(*args).stdout)
            self.assertAlmostEqual(result["meter_comparison"]["estimated_minus_measured"], -.01)
            finding = result["meter_review"]
            self.assertEqual(json.loads(run(*args, "--acknowledge", finding["id"]).stdout)["meter_review"]["status"],
                             "acknowledged")
            stale = run(*args, "--acknowledge", "wrong")
            self.assertNotEqual(stale.returncode, 0)
            self.assertFalse(stale.stdout)
            self.assertEqual([p.read_bytes() for p in paths], originals)
            paths[2].write_text(json.dumps(meter).replace('"end_reading": 1.51',
                                                         '"end_reading": 10000000000000000.51'))
            lossy = run("--review-tolerance", ".01")
            self.assertNotEqual(lossy.returncode, 0)
            self.assertFalse(lossy.stdout)
            self.assertIn(b"loses precision", lossy.stderr)

    def test_rejects_unqualified_windows(self):
        first = self.window(2**32 - 30000, 0, 60, 0)
        with self.assertRaises(ValueError):
            calibrate([first], "FAN1", "Wh")
        for fault in ("overlap", "missing", "moving", "gap", "port", "unit", "meter_boot", "board", "end", "reset"):
            history, meter = self.window(0 if fault == "overlap" else 30000, 100, 60, 1)
            if fault in ("missing", "moving"):
                history["series"][0]["values"][1] = None if fault == "missing" else 99
            elif fault == "gap":
                del history["samples"][1]
                del history["series"][0]["values"][1]
            elif fault == "board":
                history["capture"]["cube_id"] = meter["cube_id"] = "grova-core-001122AABBCD"
            elif fault != "overlap":
                field, value = {"port": ("port", "FAN2"), "unit": ("unit", "mL"),
                                "meter_boot": ("boot_session_id", "cd" * 8), "end": ("end_uptime_ms", 1),
                                "reset": ("end_reading", 0)}[fault]
                meter[field] = value
            with self.subTest(fault=fault), self.assertRaises(ValueError):
                calibrate([first, (history, meter)], "FAN1", "Wh")


class VariableUsageTest(unittest.TestCase):
    def setUp(self):
        self.curve = {"port": "FAN1", "rate_unit": "W", "points": [[0, 0], [50, 10], [100, 70]]}
        self.history = {"volatile": True, "interval_s": 30, "samples": [{"uptime_ms": x} for x in
                        (2**32 - 20000, 10000, 40000)],
                        "series": [{"source": "FAN1", "signal": "actuation.percent", "kind": "output",
                                    "unit": "%", "values": [0, 100, 0]}]}

    def test_integrates_crossed_curve_segments_in_both_directions(self):
        report = estimate_variable(self.history, self.curve)
        self.assertEqual(report["span_ms"]["covered"], 60000)
        self.assertEqual(report["estimated_energy_wh"], 22.5 / 60)
        self.curve["rate_unit"] = "mL/s"
        self.assertEqual(estimate_variable(self.history, self.curve)["estimated_volume_ml"], 22.5 * 60)
        self.history["series"][0]["values"] = [75, 75, 75]
        self.assertEqual(estimate_variable(self.history, self.curve)["estimated_volume_ml"], 40 * 60)

    def test_meter_comparison_checks_identity_endpoints_units_and_complete_coverage(self):
        identity = {"cube_id": "grova-core-001122AABBCC", "boot_session_id": "ab" * 8}
        self.history["capture"] = identity
        meter = {**identity, "port": "FAN1", "unit": "Wh", "start_uptime_ms": 2**32 - 20000,
                 "end_uptime_ms": 40000, "start_reading": 10, "end_reading": 10.5}
        def compare(record):
            return estimate_variable(self.history, self.curve, record)["meter_comparison"]
        self.assertEqual(compare(meter), {"unit": "Wh", "measured": 0.5, "coverage_complete": True,
                                         "estimated_minus_measured": -0.125})
        for field, wrong in (("cube_id", None), ("boot_session_id", "00" * 8), ("port", "FAN2"),
                             ("unit", "mL"), ("end_uptime_ms", 40001), ("start_reading", True),
                             ("end_reading", 9)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                compare({**meter, field: wrong})
        self.curve["rate_unit"] = "mL/s"
        volume = {**meter, "unit": "mL", "end_reading": 10}
        self.assertEqual(compare(volume)["estimated_minus_measured"], 1350)
        self.history["series"][0]["values"][-1] = None
        self.assertEqual(compare(volume), {"unit": "mL", "measured": 0, "coverage_complete": False,
                                          "estimated_minus_measured": None})
        del self.history["capture"]
        with self.assertRaises(ValueError):
            compare(volume)

    def test_board_specific_curve_requires_matching_capture(self):
        self.curve["cube_id"] = "grova-core-001122AABBCC"
        with self.assertRaises(ValueError):
            estimate_variable(self.history, self.curve)
        self.history["capture"] = {"cube_id": "grova-core-001122AABBCC", "boot_session_id": "ab" * 8}
        self.assertIsNotNone(estimate_variable(self.history, self.curve)["estimated_energy_wh"])
        self.curve["cube_id"] = "grova-core-001122AABBCD"
        with self.assertRaises(ValueError):
            estimate_variable(self.history, self.curve)

    def test_gaps_missing_and_uncalibrated_spans_remain_visible(self):
        self.history["samples"].append({"uptime_ms": 100000})
        self.history["series"][0]["values"] = [None, 50, 99, 75]
        self.curve["points"] = [[25, 5], [90, 50]]
        report = estimate_variable(self.history, self.curve)
        self.assertIsNone(report["estimated_energy_wh"])
        self.assertEqual(report["span_ms"], {"covered": 0, "capture_gap": 60000, "missing_command": 30000,
                                             "outside_curve": 30000})
        for changes in ({"port": "OUT12_1"}, {"rate_unit": "%"}, {"points": [[0, 1], [0, 2]]},
                        {"points": [[False, 1], [90, 2]]}, {"points": [[0, -1], [90, 2]]},
                        {"points": [[0, 1], [100, float("inf")]]}):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                estimate_variable(self.history, {**self.curve, **changes})


class DigitalUsageTest(unittest.TestCase):
    def setUp(self):
        self.port = "OUT12_1"
        self.before = {"cube_id": "grova-core-123456abcdef", "firmware_elf_sha256": "a" * 64,
                       "boot_session_id": "0" * 16, "equipment_revision": 1, "uptime_s": 100,
                       "equipment": [{"id": "dev2", "output": self.port, "profile": "pump", "name": "private"}],
                       "outputs": [{"id": self.port, "kind": "switch", "assigned": True, "device_slot": 1,
                                    "commanded_usage_since_boot": {"on_ms": 3000, "starts": 1}}]}
        self.after = copy.deepcopy(self.before)
        self.after["uptime_s"] += 3600
        self.after["outputs"][0]["commanded_usage_since_boot"].update(on_ms=1803000, starts=4)

    def test_units_and_cli(self):
        with tempfile.TemporaryDirectory() as directory:
            files = [Path(directory) / name for name in ("start.json", "end.json")]
            for file, data in zip(files, (self.before, self.after)):
                file.write_text(json.dumps(data))
            result = subprocess.run([sys.executable, str(ROOT / "tools/estimate_digital_usage.py"),
                                     *files, "--output", self.port, "--watts", "4", "--ml-per-second", ".5"],
                                    capture_output=True, text=True, check=True)
            self.assertEqual(json.loads(result.stdout), {"output": self.port, "device_id": "dev2",
                             "elapsed_uptime_s": 3600, "commanded_on_ms": 1800000, "commanded_starts": 3,
                             "fixed_power_w": 4, "estimated_energy_wh": 2, "fixed_flow_ml_per_s": 0.5,
                             "estimated_volume_ml": 900})
            files[0].write_bytes(b" " * (STATUS_MAX_BODY + 1))
            with self.assertRaises(ValueError):
                read_status(files[0])

    def test_ambiguous_status_does_not_change_existing_ledger(self):
        with tempfile.TemporaryDirectory() as directory:
            start, end, ledger = (Path(directory) / name for name in ("start.json", "end.json", "ledger.sqlite"))
            start.write_text(json.dumps(self.before))
            valid = json.dumps(self.after)
            end.write_text(valid)
            cmd = [sys.executable, ROOT / "tools/estimate_digital_usage.py", start, end,
                   "--output", self.port, "--watts", "4", "--ledger", ledger]
            subprocess.run(cmd, check=True, capture_output=True)
            previous = ledger.read_bytes()
            for raw in (valid.replace('"boot_session_id":', '"boot_session_id":"ambiguous","boot_session_id":'),
                        valid.replace('"on_ms":', '"on_ms":0,"on_ms":'),
                        valid.replace('"starts":', '"starts":NaN,"starts":'),
                        valid.replace('"uptime_s": 3700', '"uptime_s": 1e400')):
                with self.subTest(raw=raw):
                    end.write_text(raw)
                    result = subprocess.run(cmd, text=True, capture_output=True)
                    self.assertEqual((result.returncode, result.stdout), (1, ""))
                    self.assertRegex(result.stderr, "Duplicate field|Non-finite number")
                    self.assertEqual(ledger.read_bytes(), previous)

    def test_direct_switch_requires_exclusive_slot_and_port_before_import(self):
        other = {"id": "dev1", "profile": "light_0_10v", "output": "0_10V_OUT_1",
                 "power_output": "OUT12_2"}
        valid = copy.deepcopy([self.before, self.after])
        for status in valid:
            status["equipment"].append(other)
        self.assertEqual(estimate(*valid, self.port, watts=4)["estimated_energy_wh"], 2)
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            for conflict in ("companion", "self", "second port", "profile"):
                for index in range(2):
                    pair = copy.deepcopy(valid)
                    status = pair[index]
                    if conflict == "companion":
                        status["equipment"][1]["power_output"] = self.port
                    elif conflict == "self":
                        status["equipment"][0]["power_output"] = self.port
                    elif conflict == "second port":
                        status["outputs"].append({**status["outputs"][0], "id": "OUT12_2"})
                    else:
                        status["equipment"][0]["profile"] = "light_0_10v"
                    with self.subTest(conflict=conflict, endpoint=index), self.assertRaisesRegex(
                            ValueError, "Ambiguous equipment assignment"):
                        estimate(*pair, self.port, watts=4, ledger=ledger)
                    self.assertFalse(ledger.exists())

    def test_status_identity_must_agree_before_opening_the_ledger(self):
        info = dict(firmware_ota={"running_slot": "ota_0"}, firmware_image_sha256="bc" * 32,
                    chip_revision=1, firmware_version="test")
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            for left, right in ((dict(firmware_elf_sha256="0" * 64), dict(firmware_elf_sha256="0" * 64)),
                                (info, dict(info, firmware_version="other")),
                                (info, dict(info, firmware_ota={"running_slot": "ota_1"})),
                                (info, dict(info, chip_revision=True)),
                                (info, dict(info, firmware_image_sha256="de" * 32)),
                                (info, {})):
                with self.subTest(right=right), self.assertRaises(ValueError):
                    estimate(dict(self.before, **left), dict(self.after, **right), self.port, 4, ledger=ledger)
                self.assertFalse(ledger.exists())

    def test_disjoint_windows_keep_one_image_and_slot_per_boot(self):
        info = dict(firmware_ota={"running_slot": "ota_0"}, firmware_image_sha256="bc" * 32)
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            def record(left, right, context):
                return estimate(dict(left, **context), dict(right, **context), self.port, 4,
                                ledger=ledger)["recorded_windows"]
            first = record(self.before, self.after, info)
            later = dict(self.after, uptime_s=4000)
            for changed in (dict(info, firmware_ota={"running_slot": "ota_1"}),
                            dict(info, firmware_image_sha256="de" * 32), {}):
                with self.subTest(changed=changed), self.assertRaises(ValueError):
                    record(self.after, later, changed)
            self.assertEqual(record(self.before, self.after, info), first)
            self.assertEqual(record(self.after, later, info)["windows"], 2)
            other = dict(info, boot_session_id="1" * 16, firmware_ota={"running_slot": "ota_1"})
            self.assertEqual(record(self.before, self.after, other)["observed_boots"], 2)

    def test_legacy_usage_ledger_gains_a_boot_pin_without_recounting(self):
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            def replay(version):
                return estimate(dict(self.before, firmware_version=version), dict(self.after, firmware_version=version),
                                self.port, 4, ledger=ledger)["recorded_windows"]
            first = replay("test")
            with sqlite3.connect(ledger) as db:
                db.execute("DROP TABLE boot_context")
            db.close()
            self.assertEqual(replay("test"), first)
            with self.assertRaises(ValueError):
                replay("other")
            with sqlite3.connect(ledger) as db:
                db.execute("INSERT INTO binding SELECT * FROM binding")
            db.close()
            with self.assertRaises(ValueError):
                replay("test")

    def test_ledger_retry_restart_and_disjoint_windows(self):
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            def run(a, b):
                return estimate(a, b, self.port, 4, .5, ledger=ledger)["recorded_windows"]
            def snap(time, ms, starts, boot="0" * 16):
                row = copy.deepcopy(self.before)
                row.update(uptime_s=time, boot_session_id=boot)
                row["outputs"][0]["commanded_usage_since_boot"].update(on_ms=ms, starts=starts)
                return row
            first = run(self.before, self.after)
            self.assertEqual(first, run(self.before, self.after))
            # Insert a later window first, then bridge matching boundaries in reverse arrival order.
            third = snap(3800, 1823000, 7)
            end = snap(4000, 1825000, 9)
            separated = run(third, end)
            self.assertEqual((separated["windows"], separated["observed_uptime_s"]), (2, 3800))
            self.assertEqual(separated["gap_uptime_s"], 100)
            contiguous = run(self.after, third)
            self.assertEqual(contiguous["observed_uptime_s"], 3900)
            self.assertEqual(contiguous["gap_uptime_s"], 0)
            second_boot = "1" * 16
            rebooted = run(snap(10, 100, 1, second_boot), snap(20, 350, 2, second_boot))
            self.assertEqual(rebooted, dict(windows=4, observed_boots=2, observed_uptime_s=3910, gap_uptime_s=0,
                             commanded_on_ms=1822250, commanded_starts=9, fixed_power_w=4,
                             estimated_energy_wh=4 * (1822250 / 3600000), fixed_flow_ml_per_s=.5,
                             estimated_volume_ml=911.125))
            for a, b in ((self.before, third), (snap(300, 6000, 2), self.after),
                         (snap(4000, 1825001, 9), snap(4010, 1825250, 10)),
                         (snap(10000, 1000, 1), snap(10001, 1050, 2)),
                         (snap(4001, 1835000, 11), snap(4002, 1835100, 12)),
                         ({**self.before, "equipment_revision": 2}, {**self.after, "equipment_revision": 2})):
                with self.assertRaises(ValueError):
                    run(a, b)
            self.assertEqual(run(self.before, self.after), rebooted)
            self.assertNotIn(b"private", ledger.read_bytes())

    def test_corrupt_historical_window_rolls_back_other_boot(self):
        for damage in ("end_s=start_s", "last_ms=-1", "first_ms=1.25", "first_starts=0", "last_starts=4294967295",
                       "first_starts=last_starts+1", "boot='bad'", "last_ms=4100000"):
            with self.subTest(damage=damage), tempfile.TemporaryDirectory() as directory:
                ledger = Path(directory) / "usage.sqlite"
                estimate(self.before, self.after, self.port, 4, ledger=ledger)
                with sqlite3.connect(ledger) as db:
                    db.execute(f"UPDATE windows SET {damage}")
                db.close()
                new = {"boot_session_id": "1" * 16}
                with self.assertRaises(ValueError):
                    estimate(dict(self.before, **new), dict(self.after, **new), self.port, 4, ledger=ledger)
                with sqlite3.connect(ledger) as db:
                    self.assertEqual(db.execute("SELECT COUNT(*) FROM windows").fetchone(), (1,))
                    self.assertEqual(db.execute("SELECT COUNT(*) FROM boot_context").fetchone(), (1,))
                db.close()

    def test_one_second_rounding_tolerance_cannot_accumulate(self):
        def snap(t, ms):
            sample = copy.deepcopy(self.before)
            sample["uptime_s"] = t
            sample["outputs"][0]["commanded_usage_since_boot"]["on_ms"] = ms
            return sample
        a, b, c = snap(101, 3000), snap(102, 4800), snap(103, 6600)
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            estimate(b, c, self.port, 4, ledger=ledger)
            with self.assertRaises(ValueError):
                estimate(a, b, self.port, 4, ledger=ledger)
            fixed = estimate(snap(101, 4000), b, self.port, 4, ledger=ledger)
            self.assertEqual(fixed["recorded_windows"]["commanded_on_ms"], 2600)

    def test_concurrent_overlapping_writers_publish_one_window(self):
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "usage.sqlite"
            gate = Barrier(2)
            def store(start):
                gate.wait(timeout=5)
                try:
                    return estimate(start, self.after, self.port, 4, ledger=ledger)["recorded_windows"]
                except ValueError as error:
                    self.assertIn("Overlapping", str(error))
                    return None
            starts = [self.before, {**self.before, "uptime_s": self.before["uptime_s"] + 10}]
            with ThreadPoolExecutor(max_workers=2) as pool:
                outcomes = list(pool.map(store, starts))
            winner, = [i for i, outcome in enumerate(outcomes) if outcome is not None]
            retry = estimate(starts[winner], self.after, self.port, 4, ledger=ledger)["recorded_windows"]
            self.assertEqual(retry, outcomes[winner])
            self.assertEqual((retry["windows"], retry["gap_uptime_s"]), (1, 0))

    def test_ledger_cli_survives_restart_and_ignores_foreign_database(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            files = [root / name for name in ("a.json", "b.json")]
            for file, sample in zip(files, (self.before, self.after)):
                file.write_text(json.dumps(sample))
            ledger = root / "ledger.sqlite"
            cmd = [sys.executable, str(ROOT / "tools/estimate_digital_usage.py"), *files,
                   "--output", self.port, "--watts", "4", "--ledger", ledger]
            output = subprocess.check_output(cmd)
            self.assertEqual(subprocess.check_output(cmd), output)
            self.assertEqual(json.loads(output)["recorded_windows"]["windows"], 1)
            foreign = root / "foreign.sqlite"
            db = sqlite3.connect(foreign)
            db.execute("CREATE TABLE unrelated(value)")
            db.close()
            original = foreign.read_bytes()
            self.assertNotEqual(subprocess.run([*cmd[:-1], foreign], capture_output=True).returncode, 0)
            self.assertEqual(original, foreign.read_bytes())

    def test_commanded_time_requires_a_start_in_that_boot(self):
        first = copy.deepcopy(self.before)
        usage = first["outputs"][0]["commanded_usage_since_boot"]
        usage["starts"] = 0
        with self.assertRaisesRegex(ValueError, "without a start"):
            estimate(first, self.after, self.port, watts=2)
        usage["on_ms"] = 0
        estimate(first, self.after, self.port, watts=2)
        usage["starts"] = 1
        estimate(first, self.after, self.port, watts=2)

    def test_inactive_and_subsecond(self):
        for duration in (0, 1, 250):
            self.after["outputs"][0]["commanded_usage_since_boot"].update(on_ms=3000 + duration, starts=1)
            report = estimate(self.before, self.after, self.port, millilitres_per_second=2)
            self.assertEqual(report["estimated_volume_ml"], duration / 500)
            self.assertNotIn("estimated_energy_wh", report)

    def test_identity_order_and_assignment(self):
        for key, value in (("cube_id", "grova-core-123456abcde0"), ("boot_session_id", "1" * 16),
                           ("firmware_elf_sha256", "b" * 64), ("equipment_revision", True),
                           ("equipment_revision", 2), ("uptime_s", 100), ("uptime_s", 99),
                           ("equipment", []), ("outputs", self.after["outputs"] * 2)):
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                estimate(self.before, {**self.after, key: value}, self.port, watts=2)
        for key, value in (("profile", "switch"), ("output", "OUT5_1"), ("id", "dev1")):
            mutated = copy.deepcopy(self.after)
            mutated["equipment"][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                estimate(self.before, mutated, self.port, watts=2)

    def test_counters_and_ratings(self):
        for key, value in (("on_ms", 2999), ("on_ms", 4000000), ("on_ms", True),
                           ("starts", 0), ("starts", 2**32 - 1)):
            mutated = copy.deepcopy(self.after)
            mutated["outputs"][0]["commanded_usage_since_boot"][key] = value
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                estimate(self.before, mutated, self.port, watts=2)
        for port, rate in ((self.port, None), (self.port, 0), (self.port, float("nan")),
                           (self.port, float("inf")), ("FAN1", 3), ("0_10V_OUT_1", 8)):
            with self.subTest(port=port, rate=rate), self.assertRaises(ValueError):
                estimate(self.before, self.after, port, watts=rate)


if __name__ == "__main__":
    unittest.main()
