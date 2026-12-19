"""Check pump trace edge bounds and keep physical flow evidence independent."""

import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from analyze_pump_trace import analyze, cutoff_observation
from analyze_off_trace import analyze as analyze_off
from record_soak import FOUNDER_OUTPUT_IDS, STATUS_MAX_BODY
from check_ota_test import BOARD, STATUS, ota_image


def capture(values, **overrides):
    options = dict(command="5", early="1", late="1", on_level="4", off_level="1", max_gap="1", uncertainty="0")
    options.update(overrides)
    csv = "time_ms,load_signal\n" + "".join(f"{tick},{value}\n" for tick, value in values)
    return analyze(io.StringIO(csv), **options)


class OffTraceTest(unittest.TestCase):
    def setUp(self):
        self.channels = [("FAN1", "4", "1", "0.1"), ("OUT5_1", "1", "4", "0.1")]
        self.trace = "time_ms,OUT5_1,FAN1\n-1,0,5\n0,0.9,4.1\n1,0,5\n2,0,5\n3,0,5\n"

    def check(self, text=None, channels=None, cover=("0", "2"), gap="1.2", uncertainty="0.1", **opts):
        return analyze_off(io.StringIO(text or self.trace), channels or self.channels, cover, gap, uncertainty, **opts)

    def test_threshold_polarity_and_uncertainty(self):
        report = self.check()
        self.assertEqual(report["electrical_verdict"], "PASS")
        self.assertEqual(report["samples_inside_interval"], 1)
        self.assertFalse(report["all_outputs"])
        for row, expected in (("0.900000000001,5", "INCONCLUSIVE"), ("0,4.099", "INCONCLUSIVE"),
                              ("4,5", "INCONCLUSIVE"), ("0,1", "INCONCLUSIVE"),
                              ("4.1,5", "FAIL"), ("0,0.9", "FAIL")):
            with self.subTest(row=row):
                changed = self.check(self.trace.replace("0.9,4.1", row))
                self.assertEqual(changed["electrical_verdict"], expected)
        outside = self.check(self.trace.replace("-1,0", "-1,5"), gap="0.5")
        self.assertEqual(outside["electrical_verdict"], "FAIL")
        self.assertEqual(outside["channels"]["OUT5_1"]["first_unconfirmed_off_ms"], "-1")

    def test_time_bounds_and_measurement_gaps(self):
        for cover in (("-1", "2"), ("0", "3"), ("0.2", "0.8")):
            self.assertEqual(self.check(cover=cover)["reason"], "insufficient_coverage")
        self.assertEqual(self.check(gap="1.199999999999")["reason"], "sampling_gap_exceeded")
        self.assertEqual(self.check(uncertainty="0.100000000001")["reason"], "sampling_gap_exceeded")
        self.assertEqual(self.check(self.trace.replace("2,0,5\n", ""))["reason"], "sampling_gap_exceeded")
        result = self.check(cover=("-1", "3"), gap="1", uncertainty="0")
        self.assertTrue(result["coverage_met"])
        self.assertEqual(result["electrical_verdict"], "PASS")

    def test_bad_columns_and_missing_or_invalid_measurements(self):
        for text in ("time_ms,OUT5_1,FAN1\n0,0,5\n", self.trace.replace("time_ms", "time_s"),
                     self.trace.replace("FAN1", "OUT5_1"), self.trace.replace("OUT5_1", "OUT12_1"),
                     self.trace.replace("1,0,5\n2", "0,0,5\n2"), self.trace.replace("2,0,5", "2,0"),
                     self.trace.replace("2,0,5", "2,NaN,5"), self.trace.replace("2,0,5", "2,0,1e-500"),
                     self.trace.replace("2,0,5", "2,0,0.0000000000001")):
            with self.subTest(text=text), self.assertRaises(ValueError):
                self.check(text)
        for opts in (dict(require_all_outputs=True), dict(channels=self.channels * 2), dict(cover=("2", "2")),
                     dict(gap="0"), dict(uncertainty="-1"), dict(channels=[("FAN1", "4", "4", "0")]),
                     dict(channels=[("OTHER", "0", "1", "0")]), dict(channels=[("FAN1", "0", "1", "-1")])):
            with self.subTest(opts=opts), self.assertRaises(ValueError):
                self.check(**opts)

    def test_led_pulse_between_samples(self):
        channels = [("OUT12_1", "1", "4", "0.1"), ("OUT12_2", "4", "1", "0.1")]
        trace = self.trace.replace("OUT5_1", "OUT12_1").replace("FAN1", "OUT12_2")
        self.assertNotIn("min_pulse_ms", self.check(trace, channels))
        for width in ("1", "1.2", "1.199999999999"):
            report = self.check(trace, channels, min_pulse_ms=width)
            self.assertEqual(report["electrical_verdict"], "INCONCLUSIVE")
            self.assertEqual(report["reason"], "pulse_can_fit_between_samples")
            self.assertEqual(report["min_pulse_ms"], width)
        self.assertEqual(self.check(trace, channels, min_pulse_ms="1.200000000001")["electrical_verdict"], "PASS")
        for invalid in ("0", "-1", "2.000000000001", "NaN", "1e-3"):
            with self.subTest(width=invalid), self.assertRaises(ValueError):
                self.check(trace, channels, min_pulse_ms=invalid)
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "led.csv"
            args = [sys.executable, ROOT / "tools/analyze_off_trace.py", path,
                    "--cover-ms", "0", "2", "--time-uncertainty-ms", "0.1",
                    "--max-gap-ms", "1.2", "--min-pulse-ms", "1.2"]
            for channel in channels:
                args.extend(["--channel", *channel])
            for row, code in (("1,0,5", 2), ("1,5,5", 1), ("1,0,0", 1)):
                path.write_text(trace.replace("1,0,5\n2", row + "\n2"), encoding="utf-8")
                result = subprocess.run(args, capture_output=True, text=True)
                self.assertEqual(result.returncode, code, result.stderr)
                expected = "INCONCLUSIVE" if code == 2 else "FAIL"
                self.assertEqual(json.loads(result.stdout)["electrical_verdict"], expected)

    def test_ota_trace_matches_exact_bytes_even_when_both_files_grade_off(self):
        ports = sorted(FOUNDER_OUTPUT_IDS)
        with tempfile.TemporaryDirectory() as work:
            trace = Path(work) / "private-capture.csv"
            args = [sys.executable, ROOT / "tools/analyze_off_trace.py", trace, "--require-all-outputs",
                    "--cover-ms", "0", "599", "--time-uncertainty-ms", "0", "--max-gap-ms", "1"]
            for port in ports:
                args.extend(["--channel", port, "1", "4", "0"])
            text = "time_ms," + ",".join(ports) + "\r\n"
            text += "".join(str(i) + ",0" * len(ports) + "\r\n" for i in range(600))
            data = text.encode("utf-8-sig")
            trace.write_bytes(data)
            digest = hashlib.sha256(data).hexdigest()
            pinned = [*args, "--expect-trace-sha256", digest.upper()]
            checked = json.loads(subprocess.check_output(pinned))
            self.assertEqual(checked["trace_sha256"], digest)
            self.assertTrue(checked["trace_digest_matched"])
            self.assertNotIn(trace.name, json.dumps(checked))
            for other in (data[3:], data.replace(b"\r\n", b"\n"), data[:-3] + b"1\r\n"):
                trace.write_bytes(other)
                plain = json.loads(subprocess.check_output(args))
                self.assertEqual(plain["electrical_verdict"], "PASS")
                self.assertFalse(plain["trace_digest_matched"])
                rejected = subprocess.run(pinned, capture_output=True, text=True)
                self.assertEqual((rejected.returncode, rejected.stdout), (2, ""))
                self.assertIn("Trace SHA-256 differs", rejected.stderr)

    def test_full_ota_trace_cli_and_each_individual_output(self):
        ports = sorted(FOUNDER_OUTPUT_IDS)
        with tempfile.TemporaryDirectory() as work:
            trace = Path(work) / "local-only.csv"
            args = [sys.executable, ROOT / "tools/analyze_off_trace.py", trace, "--require-all-outputs",
                    "--cover-ms", "0", "1", "--time-uncertainty-ms", "0", "--max-gap-ms", "1"]
            for port in ports:
                args.extend(["--channel", port, "1", "4", "0"])
            for active in [None, *ports, "ambiguous"]:
                values = ["5" if active == port else "2" if active == "ambiguous" else "0" for port in ports]
                trace.write_text("time_ms," + ",".join(ports) + "\n0," + ",".join(values) +
                                 "\n1," + ",".join(["0"] * len(ports)) + "\n", encoding="utf-8-sig")
                run = subprocess.run(args, capture_output=True, text=True)
                self.assertEqual(run.returncode, 2 if active == "ambiguous" else int(bool(active)), run.stderr)
                report = json.loads(run.stdout)
                self.assertTrue(report["all_outputs"])
                self.assertNotIn("local-only", run.stdout)
                if active in ports:
                    self.assertEqual(report["channels"][active]["confirmed_on_samples"], 1)
            partial = subprocess.run(args[:-5], capture_output=True, text=True)
            self.assertEqual((partial.returncode, partial.stdout), (2, ""))


class TraceTest(unittest.TestCase):
    def setUp(self):
        self.values = list(enumerate([0, 0, 5, 5, 5, 5, 5, 0, 0]))

    def test_both_polarities_and_observed_flow_bounds(self):
        for values, on, off in ((self.values, "4", "1"), ([(t,5-v) for t,v in self.values], "1", "4")):
            report = capture(values, on_level=on, off_level=off, water_stop=("10","12"))
            self.assertEqual(report["electrical_verdict"], "PASS")
            self.assertEqual(report["energized_edge_ms"], [1, 2])
            self.assertEqual(report["cutoff_edge_ms"], [6, 7])
            self.assertEqual(report["observed_width_ms"], [4, 6])
            self.assertEqual(report["water_observation"]["delay_from_electrical_cutoff_ms"], [3,6])

    def test_timing_and_threshold_uncertainty_prevent_false_pass(self):
        for changes in ({"uncertainty":"0.01"}, {"early":"0.99"}, {"late":"0.99"}):
            report = capture(self.values, **changes)
            self.assertEqual(report["reason"], "width_uncertainty_crosses_tolerance")
        between = [(t,2 if t in (1,6) else v) for t,v in self.values]
        self.assertEqual(capture(between)["observed_width_ms"], [3,7])
        for command in ("2","8"):
            self.assertEqual(capture(self.values,command=command)["electrical_verdict"], "FAIL")
        retriggered = capture(self.values+[(9,5),(10,0)], water_stop=("12","13"))
        self.assertEqual(retriggered["reason"], "multiple_observed_starts")
        self.assertNotIn("delay_from_electrical_cutoff_ms", retriggered["water_observation"])
        self.assertEqual(capture(self.values,max_gap="0.9")["reason"], "sampling_gap_exceeded")
        for partial in (self.values[2:], self.values[:7], [(0,0),(1,0)]):
            self.assertEqual(capture(partial)["electrical_verdict"], "INCONCLUSIVE")

    def test_uncertain_level_inside_pulse_leaves_single_pulse_unconfirmed(self):
        trace = [(t, 2 if t == 4 else v) for t, v in self.values]
        events = io.StringIO("time_ms,uncertainty_ms,protocol\n3,0,http\n5,0,mqtt\n")
        report = capture(trace, water_stop=("10", "12"), events=events)
        self.assertEqual(report["electrical_verdict"], "INCONCLUSIVE")
        self.assertEqual(report["reason"], "unconfirmed_steady_level")
        self.assertEqual(report["water_observation"], {"observed_stop_window_ms": [10, 12]})
        self.assertFalse(report["load_observation"]["both_protocols_observed_during_pulse"])

    def test_water_stop_delay_requires_one_complete_adequately_sampled_pulse(self):
        for trace, options in ((self.values[2:], {}), (self.values + [(9, 2)], {}), (self.values, {"max_gap": "0.5"})):
            report = capture(trace, water_stop=("10", "12"), **options)
            self.assertEqual(report["water_observation"], {"observed_stop_window_ms": [10, 12]})
        report = capture(self.values, command="8", water_stop=("10", "12"))
        self.assertEqual(report["electrical_verdict"], "FAIL")
        self.assertEqual(report["water_observation"]["delay_from_electrical_cutoff_ms"], [3, 6])

    def test_load_events_include_clock_alignment_and_edge_uncertainty(self):
        def evaluate(rows, **options):
            events = io.StringIO("time_ms,uncertainty_ms,protocol\n" + rows)
            return capture(self.values, events=events, **options)["load_observation"]

        data = "3,0.1,http\n5,0.2,mqtt\n6,0,mqtt\n10,1,http\n"
        result = evaluate(data, uncertainty="0.25")
        self.assertTrue(result["both_protocols_observed_during_pulse"])
        self.assertEqual(result["events"]["mqtt"]["ambiguous"], 1)
        self.assertEqual(result["events"]["http"]["outside"], 1)
        for options in ({}, {"max_gap": "0.5"}):
            self.assertFalse(evaluate("3,0,http\n4,2,mqtt\n", **options)["both_protocols_observed_during_pulse"])
        self.assertEqual(evaluate(data, max_gap="0.5")["events"]["http"]["unclassified"], 2)
        for data in ("3,-1,http\n", "3,0,tcp\n", "1e10000000,0,http\n"):
            with self.assertRaises(ValueError):
                evaluate(data)

    def test_invalid_or_missing_timing(self):
        for values in ([(1,0),(1,5)], [(0,"NaN"),(1,0)], [(0,0)]):
            with self.assertRaises(ValueError):
                capture(values)
        for options in ({"on_level":"1"}, {"command":"10001"}, {"uncertainty":"-1"}, {"water_stop":("5","4")}):
            with self.assertRaises(ValueError):
                capture(self.values, **options)

    def test_local_cutoff_evidence(self):
        def row(count, lag):
            return dict(deadline_count=count, last_lag_us=lag, max_lag_us=lag)

        before = dict(cube_id="bench-1", boot_session_id="01" * 8, firmware_version="founder-dev.20261214.367",
                      firmware_elf_sha256="ab" * 32, uptime_s=30, timed_digital_cutoff=row(0, 0))
        outputs = {"OUT12_1": row(1, 4), "OUT5_1": row(2, 2)}
        after = dict(before, uptime_s=31, timed_digital_cutoff=dict(row(3, 4), outputs=outputs))
        result = cutoff_observation(before, after, "OUT12_1")
        self.assertEqual((result["count_delta"], result["latest_lag_us"], result["other_port_delta"]), (1, 4, 2))
        self.assertEqual(cutoff_observation(before, after, "OUT5_1")["count_delta"], 2)
        legacy = dict(before, firmware_version="founder-dev.20261214.351")
        self.assertIn("unavailable", cutoff_observation(legacy, legacy, "OUT5_1"))
        missing = dict(after, firmware_elf_sha256="0" * 64)
        self.assertIn("unavailable", cutoff_observation(missing, missing, "OUT5_1"))
        quiet = cutoff_observation(after, after, "OUT5_1")
        self.assertEqual((quiet["count_delta"], quiet["latest_lag_us"]), (0, None))
        for changes in (dict(cube_id="bench-2"), dict(boot_session_id="ff" * 8), dict(firmware_version="other"),
                        dict(firmware_elf_sha256="ff" * 32), dict(uptime_s=29), dict(timed_digital_cutoff=None),
                        dict(timed_digital_cutoff=row(3, 4)), dict(timed_digital_cutoff=row(True, 0)),
                        dict(timed_digital_cutoff=row(2**32-1, 0))):
            with self.subTest(changes=changes):
                self.assertIn("unavailable", cutoff_observation(before, dict(after, **changes), "OUT5_1"))
        self.assertIn("unavailable", cutoff_observation(after, dict(before, uptime_s=32), "OUT5_1"))

    def test_local_cutoff_observation_keeps_same_fixture_and_slot(self):
        before = dict(cube_id="bench-1", boot_session_id="01"*8, firmware_version="founder-dev.20261214.389",
                      firmware_elf_sha256="ab"*32, uptime_s=30, hardware_profile="grova_founder_s3",
                      firmware_ota={"running_slot": "ota_1"}, equipment_revision=1,
                      timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
        after = dict(before, uptime_s=31)
        for change in (dict(equipment_revision=2), dict(equipment_revision=True), dict(equipment_revision=-1),
                       dict(firmware_ota={"running_slot": "ota_0"}), dict(firmware_ota={}),
                       dict(firmware_ota=False), dict(hardware_profile="other")):
            result = cutoff_observation(before, dict(after, **change), "OUT5_1")
            self.assertIn("unavailable", result)
            self.assertNotIn("count_delta", result)
        for key in ("equipment_revision", "hardware_profile", "firmware_ota"):
            incomplete = dict(before)
            del incomplete[key]
            self.assertIn("unavailable", cutoff_observation(incomplete, after, "OUT5_1"))
            self.assertIn("unavailable", cutoff_observation(after, incomplete, "OUT5_1"))
        result = cutoff_observation(before, after, "OUT5_1")
        self.assertEqual((result["hardware_profile"], result["running_slot"], result["equipment_revision"]),
                         ("grova_founder_s3", "ota_1", 1))
        self.assertEqual(result["uptime_s"], [30, 31])

    def test_cutoff_observations_pin_reported_build_and_silicon(self):
        before = dict(cube_id="bench-1", boot_session_id="01"*8, firmware_version="founder-dev.20261215.391",
                      firmware_elf_sha256="ab"*32, uptime_s=30, firmware_build_env="grova_founder_s3",
                      chip_revision=1, timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
        after = dict(before, uptime_s=31)
        for key, invalid in (("chip_revision", (2, True, 1.0, -1, 65535, None)),
                             ("firmware_build_env", ("grova_core_v1", "", None))):
            for value in invalid:
                with self.subTest(key=key, value=value):
                    observation = cutoff_observation(before, {**after, key: value}, "OUT5_1")
                    self.assertIn("unavailable", observation)
                    self.assertNotIn("count_delta", observation)
            partial = dict(after)
            del partial[key]
            self.assertIn("unavailable", cutoff_observation(before, partial, "OUT5_1"))
            self.assertIn("unavailable", cutoff_observation(partial, after, "OUT5_1"))
        result = cutoff_observation(before, after, "OUT5_1")
        self.assertEqual((result["firmware_build_env"], result["chip_revision"]), ("grova_founder_s3", 1))
        for invalid in (None, "0"*64, "cd"*32, 1):
            altered = dict(after, firmware_image_sha256=invalid)
            with self.subTest(digest=invalid):
                self.assertIn("unavailable", cutoff_observation(before, altered, "OUT5_1"))
                pinned = dict(before, firmware_image_sha256="aa"*32)
                self.assertIn("unavailable", cutoff_observation(pinned, altered, "OUT5_1"))

    def test_cutoff_lags_must_be_possible_across_both_snapshots(self):
        def status(total, left, right):
            def timing(count, latest, peak):
                return dict(deadline_count=count, last_lag_us=latest, max_lag_us=peak)
            outputs = {"OUT12_1": timing(*left), "OUT5_1": timing(*right)}
            return dict(cube_id="bench-1", boot_session_id="01" * 8, firmware_version="founder-dev.20261214.367",
                        firmware_elf_sha256="ab" * 32, uptime_s=30,
                        timed_digital_cutoff=dict(timing(*total), outputs=outputs))

        before = status((3, 4, 8), (2, 4, 8), (1, 2, 2))
        after = status((4, 3, 8), (3, 3, 8), (1, 2, 2))
        self.assertEqual(cutoff_observation(before, after, "OUT12_1")["latest_lag_us"], 3)
        # The global latest lag is the worst lag from the last interrupt.
        simultaneous = status((5, 6, 8), (3, 3, 8), (2, 6, 6))
        self.assertEqual(cutoff_observation(before, simultaneous, "OUT12_1")["other_port_delta"], 1)
        for invalid in (status((4, 3, 9), (3, 3, 9), (1, 2, 2)),  # impossible peak increase
                        status((4, 2, 8), (3, 3, 8), (1, 2, 2)),  # unchanged port supplied latest
                        status((3, 2, 8), (2, 4, 8), (1, 2, 2)),  # no new deadlines
                        status((5, 5, 8), (3, 3, 8), (2, 6, 6)),  # no port reported 5
                        status((3, 4, 8), (2, 4, 8), (1, 2, 3))):
            with self.subTest(invalid=invalid):
                self.assertIn("unavailable", cutoff_observation(before, invalid, "OUT12_1"))

    def test_deadlines_require_consistent_digital_usage_when_reported(self):
        def sample(count, starts, on_ms=0):
            timing = dict(deadline_count=count, last_lag_us=4, max_lag_us=4)
            return dict(cube_id="fixture", boot_session_id="01"*8, firmware_version="founder-dev.20261217.508",
                        firmware_elf_sha256="ab"*32, uptime_s=30,
                        timed_digital_cutoff=dict(timing, outputs={"OUT5_1": timing}),
                        outputs=[dict(id="OUT5_1", commanded_usage_since_boot=dict(starts=starts, on_ms=on_ms))])

        # A pulse may already be active at the first read.
        before, after = sample(1, 2, 3), sample(2, 2, 8)
        self.assertEqual(cutoff_observation(before, after, "OUT5_1")["count_delta"], 1)
        for left, right in ((sample(1, 0), after), (before, sample(2, 1)), (before, sample(2, 2, 2)),
                            (sample(1, 3), after), (before, sample(2, True)), (before, sample(2, 2**32-1)),
                            (before, dict(after, outputs=after["outputs"]*2)), (before, dict(after, outputs=[])),
                            (before, dict(after, outputs=after["outputs"] + [
                                dict(id="OUT12_1", commanded_usage_since_boot=dict(starts=0, on_ms=1))]))):
            with self.subTest(left=left, right=right):
                self.assertIn("unavailable", cutoff_observation(left, right, "OUT5_1"))

    def test_lag_limit_uses_one_new_port_deadline_independently_of_scope_width(self):
        def timing(count, latest, peak):
            return dict(deadline_count=count, last_lag_us=latest, max_lag_us=peak)

        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            trace = folder / "trace.csv"
            trace.write_text("time_ms,load_signal\n" + "".join(f"{t},{v}\n" for t, v in self.values))
            before, after = folder / "before.json", folder / "after.json"
            prior = dict(cube_id="fixture", boot_session_id="01"*8, firmware_version="founder-dev.20261215.451",
                         firmware_elf_sha256="ab"*32, uptime_s=30)
            old = timing(1, 90, 90)
            before.write_text(json.dumps(dict(prior, timed_digital_cutoff=dict(old, outputs={"OUT5_1": old}))))
            cli = [sys.executable, ROOT / "tools/analyze_pump_trace.py", trace, "--command-ms", "5",
                   "--early-ms", "1", "--late-ms", "1", "--on-level", "4", "--off-level", "1",
                   "--max-gap-ms", "1", "--edge-uncertainty-ms", "0", "--max-cutoff-lag-us"]
            local = ["--local-status", before, after, "--port", "OUT5_1"]

            def compare(limit, *, count=2, lag=4, other=False, **changes):
                outputs = {"OUT5_1": timing(count, lag, max(90, lag))}
                if other:
                    outputs["OUT12_1"] = timing(1, lag, lag)
                total = dict(timing(count + int(other), lag, max(90, lag)), outputs=outputs)
                after.write_text(json.dumps(dict(prior, timed_digital_cutoff=total, **changes)))
                run = subprocess.run([*cli, str(limit), *local], capture_output=True, text=True)
                self.assertEqual(run.returncode, 0, run.stderr)
                report = json.loads(run.stdout)
                self.assertEqual(report["electrical_verdict"], "PASS")
                return report["cutoff_lag_check"]

            for limit in (3, 4):
                self.assertEqual(compare(limit), {"required_max_us": limit, "measured_us": 4, "passed": limit == 4})
            self.assertTrue(compare(0, lag=0)["passed"])
            for changes in (dict(count=1, lag=90), dict(count=3), dict(other=True),
                            dict(boot_session_id="02"*8), dict(lag=2**32-1),
                            dict(outputs=[dict(id="OUT5_1", commanded_usage_since_boot=dict(starts=1, on_ms=5))])):
                with self.subTest(changes=changes):
                    check = compare(2**32-1, **changes)
                    self.assertIn("unavailable", check)
                    self.assertNotIn("passed", check)
            for args in (["4"], ["-1", *local]):
                invalid = subprocess.run([*cli, *args], capture_output=True, text=True)
                self.assertEqual((invalid.returncode, invalid.stdout), (2, ""))

    def test_shared_image_evidence_is_separate_from_measurements(self):
        version = "founder-dev.20261216.473"
        label = b"\x1eGROVA-FOUNDER-S3:" + version.encode() + b"\x00"
        data = ota_image(identity=label)
        base = dict(STATUS, cube_id=BOARD, boot_session_id="ab"*8, chip_revision=0, firmware_version=version,
                    firmware_image_sha256=data[-32:].hex(), firmware_ota={"running_slot": "ota_0"},
                    timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0),
                    outputs=[dict(row, voltage_setpoint=0) for row in STATUS["outputs"]])
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            trace, application = folder / "trace.csv", folder / "local-only.bin"
            trace.write_text("time_ms,load_signal\n"+"".join(f"{t},{v}\n" for t,v in self.values))
            before, after = folder / "a.json", folder / "b.json"
            for stamp, path in enumerate((before, after)):
                path.write_text(json.dumps(dict(base, uptime_s=stamp)))
            context = ["--local-status", before, after, "--application", application]
            pulse = [sys.executable, ROOT/"tools/analyze_pump_trace.py", trace, "--command-ms","5",
                     "--early-ms","1","--late-ms","1","--on-level","4","--off-level","1","--max-gap-ms","1",
                     "--edge-uncertainty-ms","0", "--port", "OUT5_1", *context]
            meter = [sys.executable, ROOT/"tools/analyze_analog_worksheet.py", ROOT/"docs/analog-worksheet.csv",
                     "--tolerance-v", "0.05", *context]
            application.write_bytes(data)
            for command, key in ((pulse, "cutoff_observation"), (meter, "status_context")):
                run = subprocess.run(command, text=True, capture_output=True)
                self.assertEqual(run.returncode, 0 if command == pulse else 2, run.stderr)
                report = json.loads(run.stdout)
                self.assertEqual(report[key]["application_sha256"], hashlib.sha256(data).hexdigest())
                self.assertNotIn("local-only", run.stdout)
            application.write_bytes(ota_image(identity=label+b"changed"))
            mismatch = subprocess.run(pulse, text=True, capture_output=True, check=True)
            report = json.loads(mismatch.stdout)
            self.assertEqual(report["electrical_verdict"], "PASS")
            self.assertIn("unavailable", report["cutoff_observation"])
            self.assertNotIn("count_delta", report["cutoff_observation"])
            rejected = subprocess.run(meter, text=True, capture_output=True)
            self.assertEqual((rejected.returncode, rejected.stdout), (2, ""))
            self.assertIn("running image", rejected.stderr)
            application.write_bytes(data)
            for change in ({"chip_revision": None}, {"firmware_image_sha256": None},
                           {"firmware_version": "founder-dev.20261216.474"}, {"firmware_elf_sha256": "01"*32}):
                obs = cutoff_observation(dict(base, **change, uptime_s=1), dict(base, **change, uptime_s=2),
                                         "OUT5_1", application=application)
                self.assertIn("unavailable", obs)
            before.write_bytes(b" " * (STATUS_MAX_BODY + 1))
            for command in (pulse, meter):
                oversized = subprocess.run(command, text=True, capture_output=True)
                self.assertEqual((oversized.returncode, oversized.stdout), (2, ""))
                self.assertIn("Oversized local status", oversized.stderr)

    def test_cli_verdict_codes(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "electrical.csv"
            path.write_text("time_ms,load_signal\n"+"".join(f"{t},{v}\n" for t,v in self.values))
            base = [sys.executable, ROOT/"tools/analyze_pump_trace.py", path, "--early-ms","1","--late-ms","1",
                    "--on-level","4","--off-level","1","--max-gap-ms","1","--edge-uncertainty-ms","0"]
            status = Path(directory) / "status.json"
            status.write_text('{"uptime_s": 1, "uptime_s": 2}')
            invalid = subprocess.run([*base, "--command-ms", "5", "--local-status", status, status,
                                      "--port", "OUT12_1"], capture_output=True, text=True)
            self.assertEqual((invalid.returncode, invalid.stdout), (2, ""))
            prior = dict(cube_id="bench-1", boot_session_id="01"*8, firmware_version="founder-dev.20261214.389",
                         firmware_elf_sha256="ab"*32, uptime_s=30, equipment_revision=1,
                         timed_digital_cutoff=dict(deadline_count=0, last_lag_us=0, max_lag_us=0))
            after = Path(directory) / "after.json"
            status.write_text(json.dumps(prior))
            after.write_text(json.dumps(dict(prior, equipment_revision=2)))
            observed = subprocess.run([*base, "--command-ms", "5", "--local-status", status, after,
                                       "--port", "OUT12_1"], capture_output=True, text=True, check=True)
            report = json.loads(observed.stdout)
            self.assertEqual(report["electrical_verdict"], "PASS")
            self.assertIn("unavailable", report["cutoff_observation"])
            for command, code in (("5",0),("8",1),("5.1",2)):
                run = subprocess.run([*base,"--command-ms",command], capture_output=True, text=True)
                self.assertEqual(run.returncode, code, run.stderr)
                self.assertNotIn("water_observation", json.loads(run.stdout))


if __name__ == "__main__":
    unittest.main()
