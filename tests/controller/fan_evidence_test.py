"""Match a synthetic duty trace to the original status bytes and one scope clock."""

import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from fan_stall_test import BOARD, snapshots
import analyze_fan_trace
from fan_stall_evidence import match_run


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class EvidenceTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        self.trace, self.record = root / "trace.csv", root / "measurement.json"
        self.paths = [root / f"{name}.json" for name in ("before", "running", "fault")]
        self.fixture("FAN1")

    def fixture(self, fan):
        self.fan = fan
        self.samples = snapshots(fan)
        # One ramp, 8 s of nonzero duty, initial and final idle margins.
        rows = [f"time_ms,{fan}"]
        for stamp in range(-500, 11001, 10):
            step = 1 + (stamp - 1000) // 250 if 1000 <= stamp < 9000 else 0
            rows.append(f"{stamp},{step * 200 / 255:.3f}")
        self.trace.write_bytes(("\ufeff" + "\r\n".join(rows) + "\r\n").encode())
        self.entry = dict(cube_id=BOARD, boot_session_id=self.samples[0]["boot_session_id"],
                          fan=fan, trace_sha256=digest(self.trace), loss_ms=["5900", "5910"])
        for path, sample, at in zip(self.paths, self.samples, (0, 5000, 10000)):
            path.write_text(json.dumps(sample))
            self.entry[path.stem] = dict(sha256=digest(path), capture_ms=[str(at - 10), str(at + 10)])
        with self.trace.open(encoding="utf-8-sig", newline="") as stream:
            self.report = analyze_fan_trace.analyze(stream, fan, ("0.10", "0.5", "0.05"),
                                                    ("5900", "5910"), "3101", "12", "1", "500")
        self.report["trace_sha256"] = digest(self.trace)

    def match(self):
        self.record.write_text(json.dumps(self.entry))
        return match_run(self.report, self.record, *self.paths)

    def command(self, limit="3101", combined=True):
        self.record.write_text(json.dumps(self.entry))
        args = [sys.executable, analyze_fan_trace.__file__, self.trace, "--fan", self.fan,
                "--levels-pct", "0.10", "0.5", "0.05", "--loss-ms", "5900", "5910",
                "--max-cutoff-ms", limit, "--max-gap-ms", "12", "--time-uncertainty-ms", "1",
                "--min-off-ms", "500"]
        if combined:
            args.extend(["--match-run", self.record, *self.paths])
        return subprocess.run(args, capture_output=True, text=True)

    def test_exact_bytes_and_latency_limits(self):
        for fan in ("FAN1", "FAN2"):
            self.fixture(fan)
            for limit, verdict, code in (("3101", "PASS", 0), ("3100", "INCONCLUSIVE", 2), ("3078", "FAIL", 1)):
                with self.subTest(fan=fan, limit=limit):
                    result = self.command(limit)
                    self.assertEqual(result.returncode, code, result.stderr)
                    report = json.loads(result.stdout)
                    self.assertEqual(report["controller"]["fan"], fan)
                    self.assertEqual(report["record_sha256"], digest(self.record))
                    self.assertEqual(report["trace_sha256"], digest(self.trace))
                    self.assertEqual(report["cutoff_delay_ms"], ["3079", "3101"])
                    self.assertEqual(report["alignment"], "consistent")
                    self.assertEqual(report["combined_verdict"], verdict)
                    self.assertNotIn(self.samples[0]["ip"], result.stdout)
        standalone = self.command(combined=False)
        self.assertEqual(standalone.returncode, 0)
        self.assertNotIn("combined_verdict", json.loads(standalone.stdout))

    def test_mismatch_and_duplicate_fields_never_emit_a_verdict(self):
        for path in [*self.paths, self.trace]:
            original = path.read_bytes()
            # Even a byte-order mark or an extra space changes the pinned file.
            path.write_bytes(original.removeprefix(b"\xef\xbb\xbf") if path == self.trace else original + b" ")
            failed = self.command()
            self.assertEqual((failed.returncode, failed.stdout), (2, ""))
            self.assertNotIn("Traceback", failed.stderr)
            path.write_bytes(original)
        self.record.write_text('{"fan":"FAN1","fan":"FAN1"}')
        with self.assertRaisesRegex(ValueError, "uplicate"):
            match_run(self.report, self.record, *self.paths)

    def test_reject_substituted_record_and_malformed_windows(self):
        for key, value in (("fan", "FAN2"), ("cube_id", "grova-core-112233445566"),
                           ("boot_session_id", "ab"*7+"00"), ("loss_ms", ["5900", "5911"]),
                           ("loss_ms", ["5900", "5800"]), ("running", None)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.fixture("FAN1")
                self.entry[key] = value
                self.match()
        for pair in ([1, 2], ["2", "1"], ["2"], ["1", "NaN"], None):
            with self.subTest(pair=pair), self.assertRaises(ValueError):
                self.fixture("FAN1")
                self.entry["running"]["capture_ms"] = pair
                self.match()

    def test_capture_windows_must_fit_their_full_phase(self):
        for phase, interval in (("before", ["-500", "0"]), ("before", ["0", "989"]),
                                ("running", ["1001", "4500"]), ("running", ["5000", "5900"]),
                                ("fault", ["9001", "9500"]), ("fault", ["9900", "11000"])):
            self.fixture("FAN1")
            self.entry[phase]["capture_ms"] = interval
            self.assertEqual(self.match()["alignment"], "capture_outside_phase")

    def test_status_ages_need_one_common_boot_origin(self):
        self.samples[2]["uptime_s"] += 2
        self.paths[2].write_text(json.dumps(self.samples[2]))
        self.entry["fault"]["sha256"] = digest(self.paths[2])
        result = self.match()
        self.assertEqual(result["alignment"], "inconsistent_boot_clock")
        self.assertEqual(result["combined_verdict"], "INCONCLUSIVE")

    def test_both_command_counters_must_fit_one_start(self):
        for index in (1, 2):
            self.fixture("FAN1")
            self.samples[index]["fan1"]["commanded_usage_since_boot"]["on_ms"] += 200
            path = self.paths[index]
            path.write_text(json.dumps(self.samples[index]))
            self.entry[path.stem]["sha256"] = digest(path)
            run = self.command()
            self.assertEqual(run.returncode, 2)
            result = json.loads(run.stdout)
            self.assertEqual(result["electrical_verdict"], "PASS")
            self.assertEqual(result["alignment"], "inconsistent_pwm_duration")
            self.assertEqual(result["combined_verdict"], "INCONCLUSIVE")

    def test_running_uptime_is_read_before_accumulated_duty(self):
        # The boot can fit the windows only if uptime 106 begins after
        # 5500 ms. The running counter must already have been read by 5002.
        self.entry["before"]["capture_ms"] = ["500", "500"]
        self.entry["running"]["capture_ms"] = ["4990", "5700"]
        self.entry["fault"]["capture_ms"] = ["10500", "10500"]
        self.samples[1]["uptime_s"] = 106
        self.paths[1].write_text(json.dumps(self.samples[1]))
        self.entry["running"]["sha256"] = digest(self.paths[1])
        self.assertEqual(self.match()["alignment"], "inconsistent_pwm_duration")

    def test_late_fault_snapshot_cannot_extend_the_available_grace(self):
        for sample, path in zip(self.samples, self.paths):
            sample["fan_control"]["fan1"]["stall_fault_delay_ms"] = 9900
            path.write_text(json.dumps(sample))
            self.entry[path.stem]["sha256"] = digest(path)
        # The electrical cutoff was complete by 9001 ms, even though
        # the status was collected after the configured delay.
        self.assertEqual(self.match()["alignment"], "cutoff_before_grace")

    def test_first_start_has_no_fractional_carry_from_earlier_usage(self):
        # Effective start upper bound of 988.5 ms is below the earliest
        # measured start (989 ms). Only prior usage could supply the 0.5 ms.
        self.entry["running"]["capture_ms"] = ["4988.5", "4988.5"]
        self.assertEqual(self.match()["alignment"], "inconsistent_pwm_duration")
        for sample, path in zip(self.samples, self.paths):
            sample["fan1"]["commanded_usage_since_boot"]["starts"] += 1
            path.write_text(json.dumps(sample))
            self.entry[path.stem]["sha256"] = digest(path)
        self.assertEqual(self.match()["alignment"], "consistent")

    def test_restart_stays_visible_when_no_single_pulse_can_be_matched(self):
        self.trace.write_bytes(self.trace.read_bytes() + b"11010,1\r\n")
        self.entry["trace_sha256"] = digest(self.trace)
        run = self.command()
        self.assertEqual(run.returncode, 2)
        report = json.loads(run.stdout)
        self.assertEqual(report["electrical_verdict"], "FAIL")
        self.assertEqual(report["combined_verdict"], "INCONCLUSIVE")
        self.assertEqual(report["alignment"], "missing_single_pulse")


if __name__ == "__main__":
    unittest.main()
