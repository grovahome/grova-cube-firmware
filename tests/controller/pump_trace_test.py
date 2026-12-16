"""Check pump trace edge bounds and keep physical flow evidence independent."""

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


def capture(values, **overrides):
    options = dict(command="5", early="1", late="1", on_level="4", off_level="1", max_gap="1", uncertainty="0")
    options.update(overrides)
    csv = "time_ms,load_signal\n" + "".join(f"{tick},{value}\n" for tick, value in values)
    return analyze(io.StringIO(csv), **options)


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
                            dict(boot_session_id="02"*8), dict(lag=2**32-1)):
                with self.subTest(changes=changes):
                    check = compare(2**32-1, **changes)
                    self.assertIn("unavailable", check)
                    self.assertNotIn("passed", check)
            for args in (["4"], ["-1", *local]):
                invalid = subprocess.run([*cli, *args], capture_output=True, text=True)
                self.assertEqual((invalid.returncode, invalid.stdout), (2, ""))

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
