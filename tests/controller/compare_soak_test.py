"""Check that soak comparisons preserve the bench fixture and measurement window."""

from pathlib import Path
import json
import subprocess
import tempfile
import sys
import unittest


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from compare_soak import compare_reports, compare_status_windows
from record_soak import FOUNDER_OUTPUT_IDS, summarize_rows


def capture(build="before", slot="ota_0", boot="0123456789abcdef", route="weekly", size=90, peak=12,
            second_sensor="SHT4x@ch3/0x44", second_sample=None, extra_reads=(), encoding=None):
    start = {"type": "start", "firmware": build, "duration_s": 5, "interval_s": 5,
             "history_routes": [route], "history_series": ["SHT4x@ch3/0x44", "climate.temperature_c"]}
    sample = {"type": "sample", "healthy": True, "cube_id": "test-founder",
              "firmware_elf_sha256": ("a" if build == "before" else "b") * 64, "equipment_revision": 1,
              "running_slot": slot, "boot_session_id": boot, "paused": True, "mqtt_connected": False,
              "output_duties": dict.fromkeys(FOUNDER_OUTPUT_IDS, 0), "configured_equipment_count": 2,
              "automatic_rule_count": 3, "valid_sensor_count": 1, "valid_sensor_sources": ["SHT4x@ch3/0x44"],
              "free_heap": 4000, "bytes": size, "read_ms": peak}
    if encoding:
        start["status_encoding"] = encoding
        sample.update(content_encoding="identity" if encoding == "alternating" else encoding, decoded_bytes=size)
    return summarize_rows(start, [
        {**sample, "uptime_s": 100, "elapsed_s": 0},
        {"type": "history_request", "elapsed_s": 1, "route": route, "status": 200, "bytes": 25, "read_ms": peak},
        *extra_reads,
        {**sample, "uptime_s": 105, "elapsed_s": 5, "valid_sensor_sources": [second_sensor],
         **(second_sample or {})},
        {"type": "finished", "elapsed_s": 5},
    ])


class CompareSoakTest(unittest.TestCase):
    def test_idle_counter_evidence_is_required_per_window_on_request(self):
        usage = {port: dict(on_ms=2**32, starts=7) for port in FOUNDER_OUTPUT_IDS}
        cutoff = dict(deadline_count=2, last_lag_us=50, max_lag_us=60)
        start = dict(type="start", firmware="test", interval_s=1, duration_s=2)
        sample = dict(type="sample", healthy=True, paused=True, cube_id="board", firmware_elf_sha256="a"*64,
                      equipment_revision=1, boot_session_id="ab"*8, output_duties=dict.fromkeys(FOUNDER_OUTPUT_IDS, 0),
                      valid_sensor_count=1, valid_sensor_sources=["sensor"], configured_equipment_count=0,
                      automatic_rule_count=0, output_command_usage=usage, timed_digital_cutoff=cutoff)
        with tempfile.TemporaryDirectory() as directory:
            before, after = (Path(directory) / name for name in ("before.jsonl", "after.jsonl"))
            def write(path, **change):
                rows = [start, dict(sample, elapsed_s=0, uptime_s=10),
                        dict(sample, elapsed_s=1, uptime_s=11, **change),
                        dict(sample, elapsed_s=2, uptime_s=12), dict(type="finished", elapsed_s=2)]
                path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
            write(before)
            for changes in (dict(timed_digital_cutoff=dict(cutoff, deadline_count=3)),
                            dict(output_command_usage=dict(usage, OUT5_1=dict(on_ms=2**32, starts=8))),
                            dict(output_command_usage=dict(usage, OUT12_1=dict(on_ms=2**32+1, starts=7))),
                            dict(output_command_usage=dict(usage, FAN1=dict(on_ms=2**32, starts=6)))):
                write(after, **changes)
                with self.subTest(changes=changes), self.assertRaisesRegex(ValueError, "counter changed"):
                    compare_status_windows(before, after, 2)
            for changes in (dict(timed_digital_cutoff=None), dict(output_command_usage=dict(usage, OUT5_1=None))):
                write(after, **changes)
                report = compare_status_windows(before, after, 2)
                self.assertFalse(report["runs"]["after"]["idle_counters"]["complete"])
                with self.assertRaisesRegex(ValueError, "Incomplete"):
                    compare_status_windows(before, after, 2, require_idle_counters=True)
            script = Path(__file__).resolve().parents[2] / "tools/compare_soak.py"
            cmd = [sys.executable, script, before, after, "--require-idle-counters"]
            for options in ([], ["--status-window-s", "2"]):
                write(after, output_command_usage={})
                rejected = subprocess.run([*cmd, *options], capture_output=True)
                self.assertEqual((rejected.returncode, rejected.stdout), (2, b""))
                self.assertIn(b"Incomplete", rejected.stderr)
                write(after)
                result = json.loads(subprocess.check_output([*cmd, *options]))
                for run in result["runs"].values():
                    self.assertTrue(run["idle_counters"]["complete"])

    def test_cutoff_totals_must_fit_digital_starts_in_each_paused_window(self):
        def counters(**values):
            return dict(first=values, last=values, samples=2, decreased=False, delta=dict.fromkeys(values, 0))

        digital = ("OUT12_1", "OUT5_1", "OUT12_2")
        usage = {port: counters(on_ms=1000, starts=1 if port in digital else 100) for port in FOUNDER_OUTPUT_IDS}
        base = dict(capture(), output_command_usage=usage, timed_digital_cutoff_counts=counters(deadline_count=3))
        self.assertTrue(compare_reports(base, base, require_idle_counters=True)["runs"]["after"]["idle_counters"]["complete"])
        impossible = dict(base, timed_digital_cutoff_counts=counters(deadline_count=4))
        for required in (False, True):
            with self.assertRaisesRegex(ValueError, "digital starts"):
                compare_reports(base, impossible, require_idle_counters=required)
        missing = dict(impossible, output_command_usage={k: v for k, v in usage.items() if k != "OUT5_1"})
        # Missing usage prevents the sum check. It cannot explain a
        # conflicting, fully observed timer count over the same interval.
        with self.assertRaisesRegex(ValueError, "overlapping paused captures at timed_cutoffs"):
            compare_reports(base, missing)
        self.assertFalse(compare_reports(missing, missing)["runs"]["after"]["idle_counters"]["complete"])
        early = dict(base, timed_digital_cutoff_counts=counters(deadline_count=1))
        late = dict(base, controller_uptime={**base["controller_uptime"], "first_s": 200, "last_s": 205})
        for pair in ((early, late), (late, early)):
            with self.assertRaisesRegex(ValueError, "between paused captures"):
                compare_reports(*pair)
        increased = dict(usage, OUT5_1=counters(on_ms=2000, starts=3))
        compare_reports(early, dict(late, output_command_usage=increased), require_idle_counters=True)
        compare_reports(early, dict(late, boot_session_id="b" * 16), require_idle_counters=True)

    def test_saturated_or_decreasing_usage_cannot_establish_idle_runs(self):
        baseline = capture()
        self.assertFalse(compare_reports(baseline, baseline)["runs"]["before"]["idle_counters"]["complete"])
        current = dict(on_ms=42, starts=7)
        def counters(values):
            return dict(first=values, last=values, samples=2, decreased=False, delta=dict.fromkeys(values, 0))
        usage = {port: counters(current) for port in FOUNDER_OUTPUT_IDS}
        full = dict(baseline, output_command_usage=usage, timed_digital_cutoff_counts=counters(dict(deadline_count=5)))
        impossible = dict(full, output_command_usage=dict(usage, OUT5_1=counters(dict(on_ms=1, starts=0))))
        with self.assertRaisesRegex(ValueError, "without a start"):
            compare_reports(impossible, impossible)
        later = dict(full, controller_uptime={**full["controller_uptime"], "first_s": 200, "last_s": 205})
        for value in (dict(on_ms=41, starts=7), dict(on_ms=42, starts=6)):
            changed = dict(later, output_command_usage=dict(usage, OUT5_1=counters(value)))
            with self.assertRaisesRegex(ValueError, "decreased"):
                compare_reports(changed, full)
        active = dict(later, output_command_usage=dict(usage, OUT5_1=counters(dict(on_ms=50, starts=8))))
        self.assertTrue(compare_reports(full, active, require_idle_counters=True)["runs"]["after"]["idle_counters"]["complete"])
        saturated = dict(counters(dict(deadline_count=2**32-1)), delta=None)
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            compare_reports(full, dict(later, timed_digital_cutoff_counts=saturated), require_idle_counters=True)

    def test_paused_port_needs_a_new_start_for_additional_time(self):
        def totals(ms, starts=3, samples=2):
            edge = dict(on_ms=ms, starts=starts)
            return dict(first=edge, last=edge, samples=samples, decreased=False, delta=dict(on_ms=0, starts=0))

        first = dict(capture(), output_command_usage={"OUT12_1": totals(500)})
        uptime = dict(first["controller_uptime"], first_s=107, last_s=112)
        def later(port):
            return dict(first, controller_uptime=uptime,
                        output_command_usage={"OUT12_1": port, "OUT5_1": totals(800, 5)})

        invalid = later(totals(501))
        for pair in ((first, invalid), (invalid, first)):
            with self.assertRaisesRegex(ValueError, "without a new start"):
                compare_reports(*pair)
        # Uptime in whole seconds permits at most three seconds between
        # the last observation at 105 and the next one at 107.
        compare_reports(first, later(totals(3500, 4)))
        with self.assertRaisesRegex(ValueError, "exceeds the uptime gap"):
            compare_reports(first, later(totals(3501, 4)))
        compare_reports(first, later(totals(500, 4)))
        compare_reports(first, dict(invalid, boot_session_id="b" * 16))
        compare_reports(first, later(totals(3501, 4, samples=1)))

    def test_overlapping_idle_windows_share_the_same_counter_values(self):
        def interval(first, starts=2, expiries=1, samples=2):
            def fixed(**edge):
                return dict(first=edge, last=edge, samples=samples, decreased=False, delta=dict.fromkeys(edge, 0))
            report = capture()
            report["controller_uptime"].update(first_s=first, last_s=first + 5)
            report["output_command_usage"] = {"OUT5_1": fixed(on_ms=20, starts=starts)}
            report["timed_digital_cutoff_counts"] = fixed(deadline_count=expiries)
            return report

        first = interval(100)
        for changed in (interval(104, starts=3), interval(100, expiries=2)):
            for pair in ((first, changed), (changed, first)):
                with self.assertRaisesRegex(ValueError, "overlapping paused"):
                    compare_reports(*pair)
        # A single shared second, a missing boundary or a different boot
        # cannot establish that both observations covered the same time.
        compare_reports(first, interval(105, starts=3))
        compare_reports(first, interval(104, starts=3, samples=1))
        compare_reports(first, dict(interval(100, starts=3), boot_session_id="b" * 16))
        compare_reports(first, interval(104))

    def test_identity_must_be_possible_across_completed_runs(self):
        before = capture()
        for changes in ({"firmware_elf_sha256": "0" * 64}, {"firmware_elf_sha256": "b" * 64},
                        {"firmware": "new"}, {"running_slot": "ota_1"}, {"running_slot": "other"}):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                compare_reports(before, {**before, **changes})
        compare_reports(before, {**before, "firmware_elf_sha256": "A" * 64})
        compare_reports(before, capture("new", "ota_1", boot="c" * 16))

    def test_window_comparison_checks_each_identity_and_shared_boot(self):
        with tempfile.TemporaryDirectory() as directory:
            first = Path(directory) / "first.jsonl"
            second = Path(directory) / "second.jsonl"
            def write(path, firmware="test", uptime=10, **changes):
                start = dict(type="start", firmware=firmware, interval_s=1, duration_s=10)
                sample = dict(type="sample", healthy=True, paused=True, cube_id="test-founder",
                              firmware_elf_sha256="a" * 64, equipment_revision=1, boot_session_id="d" * 16,
                              output_duties=dict.fromkeys(FOUNDER_OUTPUT_IDS, 0), valid_sensor_count=1,
                              valid_sensor_sources=["sensor"], configured_equipment_count=0, automatic_rule_count=0)
                rows = [start, *[{**sample, "elapsed_s": t, "uptime_s": uptime + t, **changes} for t in range(3)]]
                path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")

            write(first)
            for changes in ({"equipment_revision": -1}, {"equipment_revision": 2**32}, {"cube_id": " "},
                            {"firmware_elf_sha256": "0" * 64}, {"running_slot": "other"}):
                write(second, **changes)
                with self.subTest(changes=changes), self.assertRaises(ValueError):
                    compare_status_windows(second, second, 2)
            for changes in ({"firmware": "new"}, {"firmware_elf_sha256": "f" * 64}, {"running_slot": "ota_1"}):
                write(second, **changes)
                with self.subTest(changes=changes), self.assertRaises(ValueError):
                    compare_status_windows(first, second, 2)
            write(second, firmware="new", boot_session_id="f" * 16, firmware_elf_sha256="f" * 64)
            compare_status_windows(first, second, 2)
            write(first, minimum_free_heap=512)
            write(second, uptime=20, minimum_free_heap=520)
            with self.assertRaisesRegex(ValueError, "low-water"):
                compare_status_windows(first, second, 2)
            write(second, uptime=20, minimum_free_heap=500)
            result = compare_status_windows(first, second, 2)
            self.assertEqual(result["uptime_relation"], "before_then_after")
            self.assertEqual(result["runs"]["after"]["controller_uptime"]["first_s"], 20)

    def test_status_prefix_keeps_errors_and_requires_observed_boundary(self):
        start = {"type": "start", "firmware": "test", "interval_s": 1, "duration_s": 10}
        sample = {"type": "sample", "healthy": True, "cube_id": "board", "firmware_elf_sha256": "a" * 64,
                  "equipment_revision": 1, "boot_session_id": "0123456789abcdef", "paused": True,
                  "output_duties": dict.fromkeys(FOUNDER_OUTPUT_IDS, 0), "valid_sensor_count": 1, "valid_sensor_sources": ["sensor"],
                  "configured_equipment_count": 0, "automatic_rule_count": 0}
        error = {"type": "error", "reason": "body_length", "advertised_bytes": 100, "received_bytes": 50}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "window.jsonl"
            def write(rows):
                path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
            rows = [start, {**sample, "elapsed_s": 0, "uptime_s": 10},
                    {**sample, "elapsed_s": 1, "uptime_s": 11}, {**error, "elapsed_s": 3}]
            write(rows)
            with self.assertRaisesRegex(ValueError, "boundary"):
                compare_status_windows(path, path, 5)
            write([*rows, {**error, "elapsed_s": 5}])
            run = compare_status_windows(path, path, 5)["runs"]["before"]
            self.assertEqual((run["samples"], run["errors"], run["max_sample_gap_s"]), (2, 1, 4))
            self.assertEqual(run["memory_minimums"]["loop_stack_low_water_min_bytes"], {"minimum_bytes": None, "samples": 0})
            self.assertEqual(run["status_poll_slots"], {"scheduled": 5, "observed": 3, "missing": 2, "repeated_attempts": 0})
            self.assertIsNone(run["history_series"])
            selected = Path(directory) / "selected.jsonl"
            source = "SHT4x@ch3/0x44"
            for signal, target in (("climate.temperature_c", path), ("climate.humidity_pct", selected)):
                series_start = {**start, "history_routes": ["sensor_series"], "history_series": [source, signal]}
                target.write_text("".join(json.dumps(row) + "\n" for row in
                                          [series_start, *rows[1:], {**error, "elapsed_s": 5}]), encoding="utf-8")
            comparison = compare_status_windows(path, selected, 5)["runs"]
            self.assertEqual(comparison["before"]["history_routes"], comparison["after"]["history_routes"])
            self.assertEqual(comparison["before"]["history_series"], [source, "climate.temperature_c"])
            self.assertEqual(comparison["after"]["history_series"], [source, "climate.humidity_pct"])
            # Five attempts can occupy just three slots. An attempt at the window boundary belongs to the next window.
            write([*rows, {**error, "elapsed_s": 3.1}, {**error, "elapsed_s": 3.9}, {**error, "elapsed_s": 5}])
            repeated = compare_status_windows(path, path, 5)["runs"]["before"]
            self.assertEqual(repeated["samples"] + repeated["errors"], 5)
            self.assertEqual(repeated["status_poll_slots"], {"scheduled": 5, "observed": 3, "missing": 2, "repeated_attempts": 2})
            write([{**start, "expected_cube_id": "other-board"}, *rows[1:], {**error, "elapsed_s": 5}])
            with self.assertRaisesRegex(ValueError, "recorded identity for cube_id"):
                compare_status_windows(path, path, 5)
            write([*rows, {**error, "elapsed_s": 5}])
            for requirements, diagnostic in (
                    ({"min_valid_sensors": 2}, "inventory minimum"),
                    ({"required_sensor_sources": ["missing"]}, "sensor source"),
                    ({"require_zero_analog_setpoints": True}, "analog setpoints")):
                write([{**start, **requirements}, *rows[1:], {**error, "elapsed_s": 5}])
                with self.assertRaisesRegex(ValueError, diagnostic):
                    compare_status_windows(path, path, 5)
            write([*rows, {**error, "elapsed_s": 5}])
            pinned = Path(directory) / "pinned.jsonl"
            pin = "a1" * 32
            snapshot = {"type": "snapshot_request", "route": "equipment_configuration",
                        "status": 200, "bytes": 32, "elapsed_s": 2, "equipment_sha256": pin}
            def write_pinned(reads):
                pinned_rows = [{**start, "expected_equipment_sha256": pin,
                                "snapshot_routes": ["equipment_configuration"]},
                               *rows[1:3], *reads, {**error, "elapsed_s": 5}]
                pinned.write_text("".join(json.dumps(row) + "\n" for row in pinned_rows), encoding="utf-8")
            write_pinned([snapshot])
            self.assertEqual(compare_status_windows(pinned, pinned, 5)["fixture"]["verified_equipment_sha256"], pin)
            baseline = [json.loads(line) for line in pinned.read_text().splitlines()]
            baseline[0]["expected_elf_sha256"] = sample["firmware_elf_sha256"]
            pinned.write_text("".join(json.dumps(row) + "\n" for row in baseline))
            def strict(changes):
                write([{**baseline[0], **changes}, *baseline[1:]])
                return compare_status_windows(pinned, path, 5, same_image_workload=True)
            self.assertEqual(strict({})["fixture"]["history_routes"], [])
            for field in ("cube_id", "equipment_revision", "boot_session_id"):
                with self.subTest(field=field), self.assertRaisesRegex(ValueError, "identity_guards"):
                    strict({"expected_" + field: sample[field]})
            # Both runs pin their own boot. Their IDs need not match.
            def pin_boot(target, boot, slot=None):
                data = [dict(baseline[0], expected_boot_session_id=boot, expected_slot=slot)]
                data.extend(dict(row, boot_session_id=boot, running_slot="ota_0") if row["type"] == "sample" else row
                            for row in baseline[1:])
                target.write_text("".join(json.dumps(row) + "\n" for row in data), encoding="utf-8")
            pin_boot(pinned, sample["boot_session_id"])
            pin_boot(path, "e" * 16, "ota_0")
            with self.assertRaisesRegex(ValueError, "identity_guards"):
                compare_status_windows(pinned, path, 5, same_image_workload=True)
            pin_boot(path, "e" * 16)
            guards = compare_status_windows(pinned, path, 5, same_image_workload=True)["fixture"]["identity_guards"]
            self.assertEqual(guards, ["boot_session_id", "firmware_elf_sha256"])
            pinned.write_text("".join(json.dumps(row) + "\n" for row in baseline))
            for changes, reason in (({"firmware":"test2"}, "firmware"), ({"expected_elf_sha256":None}, "pinned ELF"),
                                    ({"history_routes":["weekly","live"]}, "history_routes"),
                                    ({"planned_route_gap_s":45}, "planned_route_gap_s")):
                with self.assertRaisesRegex(ValueError, reason):
                    strict(changes)
            write([*rows, {**error, "elapsed_s": 5}])
            def gap_check(limit):
                report = compare_status_windows(pinned, pinned, 5, max_route_gap_s=limit)
                return report["runs"]["after"]["workload_route_gap_checks"]["snapshot/equipment_configuration"]
            self.assertEqual(gap_check(3), {"measured_s": 3, "required_max_s": 3, "passed": True})
            self.assertFalse(gap_check(2)["passed"])
            for invalid in (0, -1, float("nan"), float("inf")):
                with self.assertRaisesRegex(ValueError, "positive and finite"):
                    gap_check(invalid)
            with self.assertRaisesRegex(ValueError, "equipment digest"):
                compare_status_windows(path, pinned, 5)
            for reads in ([], [{**snapshot, "equipment_sha256": "b2" * 32}],
                          [snapshot, {**snapshot, "elapsed_s": 4, "status": 503}]):
                write_pinned(reads)
                with self.assertRaisesRegex(ValueError, "verified equipment digest"):
                    compare_status_windows(pinned, pinned, 5)
            write([*rows, {**sample, "boot_session_id": "0" * 16, "elapsed_s": 4, "uptime_s": 12},
                   {**error, "elapsed_s": 5}])
            with self.assertRaisesRegex(ValueError, "fixture evidence"):
                compare_status_windows(path, path, 5)

    def test_pinned_equipment_requires_matching_observed_content_in_both_runs(self):
        digest = "12" * 32
        def pinned(report, pin, stable=True):
            return {**report, "expected_equipment_sha256": pin,
                    "equipment_digest_evidence": {"reads": 1, "observed": 1, "first": pin, "stable": stable}}
        before = pinned(capture(), digest)
        after = capture("after", "ota_1", "abcdef0123456789")
        compare_reports(before, pinned(after, digest))
        for other in (after, pinned(after, "34" * 32), pinned(after, digest, stable=False)):
            with self.assertRaisesRegex(ValueError, "same verified equipment digest"):
                compare_reports(before, other)

    def test_unpinned_equipment_observations_must_still_agree(self):
        def measured(*digests):
            reads = [dict(type="snapshot_request", route="equipment_configuration", status=200, bytes=42,
                          elapsed_s=2+i, equipment_sha256=value) for i, value in enumerate(digests)]
            return capture(extra_reads=reads)
        digest = "ab" * 32
        before = measured(digest, digest)
        for other in (measured("cd" * 32), measured(digest, "cd" * 32), measured(digest, None),
                      measured("0" * 64), capture()):
            with self.assertRaisesRegex(ValueError, "equipment digest"):
                compare_reports(before, other)
        result = compare_reports(before, measured(digest.upper()))
        self.assertEqual(result["fixture"]["observed_equipment_sha256"], digest)
        self.assertIsNone(result["fixture"]["verified_equipment_sha256"])
        with self.assertRaisesRegex(ValueError, "equipment digest"):
            empty = dict(measured("0" * 64), expected_equipment_sha256="0" * 64)
            compare_reports(empty, empty)

    def test_fixed_transport_requires_matching_observations_in_strict_windows(self):
        pin = "a1" * 32
        start = dict(type="start", firmware="test", interval_s=1, duration_s=10, expected_equipment_sha256=pin,
                     expected_elf_sha256="a"*64, snapshot_routes=["equipment_configuration"])
        sample = dict(type="sample", healthy=True, paused=True, cube_id="board", firmware_elf_sha256="a"*64,
                      equipment_revision=1, boot_session_id="ab"*8, output_duties=dict.fromkeys(FOUNDER_OUTPUT_IDS, 0),
                      valid_sensor_count=1, valid_sensor_sources=["sensor"], configured_equipment_count=0,
                      automatic_rule_count=0, bytes=30, decoded_bytes=30, content_encoding="identity")
        read = dict(type="snapshot_request", route="equipment_configuration", status=200, bytes=42,
                    elapsed_s=2, equipment_sha256=pin)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "sample.jsonl"
            def compare(requested, observed, strict=True, **changes):
                first = dict(sample, content_encoding=observed)
                rows = [dict(start, status_encoding=requested), dict(first, elapsed_s=0, uptime_s=10),
                        dict(first, elapsed_s=1, uptime_s=11, **changes), read,
                        dict(type="error", elapsed_s=5, reason="body_length")]
                path.write_text("".join(json.dumps(row) + "\n" for row in rows), encoding="utf-8")
                return compare_status_windows(path, path, 5, same_image_workload=strict)["runs"]["before"]
            for requested, observed, changes in (("deflate", "identity", {}), ("identity", "deflate", {}),
                                                 ("identity", "identity", {"decoded_bytes": 31}),
                                                 ("deflate", "deflate", {"bytes": None}),
                                                 ("deflate", "deflate", {"content_encoding": "identity"}),
                                                 ("unknown", "identity", {})):
                with self.subTest(mode=requested, change=changes), self.assertRaisesRegex(ValueError, "encoding"):
                    compare(requested, observed, **changes)
            for mode in ("identity", "deflate"):
                self.assertEqual(compare(mode, mode)["status_transfer"]["samples_by_encoding"], {mode: 2})
            self.assertEqual(compare("deflate", "identity", False)["status_transfer"]["samples_by_encoding"],
                             {"identity": 2})
            del start["expected_equipment_sha256"]
            with self.assertRaisesRegex(ValueError, "verified equipment"):
                compare("identity", "identity")

    def test_completed_comparisons_honor_each_declared_transport(self):
        plain = capture(encoding="identity")
        compressed = capture(encoding="deflate", size=60, second_sample=dict(decoded_bytes=90))
        alternating = capture(encoding="alternating", second_sample=dict(content_encoding="deflate", bytes=60))
        for valid in (plain, compressed, alternating):
            compare_reports(plain, valid)
        alternating["alternating_status"]["modes"]["identity"]["decoded_bytes"] += 1
        with self.assertRaisesRegex(ValueError, "identity bytes"):
            compare_reports(alternating, plain)
        for mode, change in (("deflate", dict(content_encoding="identity")), ("identity", dict(decoded_bytes=91)),
                             ("identity", dict(bytes=None)), ("other", {}), ("alternating", {}),
                             ("alternating", dict(content_encoding="deflate", read_ms=None))):
            with self.subTest(mode=mode, change=change), self.assertRaisesRegex(ValueError, "encoding"):
                compare_reports(plain, capture(encoding=mode, second_sample=change))

    def test_completed_comparison_applies_recorded_route_gap(self):
        before = capture()
        with self.assertRaisesRegex(ValueError, "recorded workload route gap"):
            compare_reports({**before, "planned_route_gap_s": 1}, capture("after"))

    def test_compares_builds_and_slots_on_one_fixture(self):
        result = compare_reports(capture(), capture("after", "ota_1", "abcdef0123456789", size=86, peak=16))
        self.assertEqual(result["fixture"]["cube_id"], "test-founder")
        self.assertEqual(result["fixture"]["valid_sensor_sources"], ["SHT4x@ch3/0x44"])
        self.assertEqual(result["runs"]["after"]["running_slot"], "ota_1")
        self.assertEqual(result["runs"]["before"]["recorded_duration_s"], 5)
        self.assertEqual(result["runs"]["before"]["controller_uptime"]["first_s"], 100)
        self.assertEqual(result["runs"]["before"]["controller_uptime"]["last_s"], 105)
        self.assertEqual(result["metrics"]["status_read_peak_ms"], {"before": 12, "after": 16, "delta": 4,
                                                                "before_samples": 2, "after_samples": 2})
        self.assertEqual(result["metrics"]["status_response_peak_bytes"]["delta"], -4)
        self.assertEqual(result["workloads"]["history/weekly"]["read_peaks_ms"]["delta"], 4)
        self.assertIsNone(result["metrics"]["free_psram_min_bytes"]["delta"])

    def test_rejects_different_fixtures_or_incomplete_evidence(self):
        before = capture()
        for changes, error in (
            ({"cube_id": "other"}, "fixture differs"),
            ({"equipment_revision": 2}, "fixture differs"),
            ({"inventory_sample_counts": {}}, "inventory evidence"),
            ({"valid_sensor_inventory": {"stable": False}}, "valid sensor sources throughout"),
            ({"valid_sensor_inventory": {"stable": True, "first_sources": ["SHT4x@ch4/0x44"]}}, "fixture differs"),
            ({"firmware_elf_sha256": None}, "ELF fingerprint"),
            ({"paused_output_samples": 1}, "recorded Pause"),
            ({"controller_uptime": {"samples_with_evidence": 2, "advance_s": None}}, "uptime evidence"),
            ({"workload_checks_passed": False}, "cover all selected routes"),
        ):
            with self.subTest(changes=changes):
                with self.assertRaisesRegex(ValueError, error):
                    compare_reports(before, {**before, **changes})
        with self.assertRaisesRegex(ValueError, "history workload differs"):
            compare_reports(before, capture(route="live"))
        with self.assertRaisesRegex(ValueError, "valid sensor sources throughout"):
            compare_reports(before, capture(second_sensor="SHT4x@ch4/0x44"))

    def test_rejects_changes_within_a_single_capture(self):
        for field, value in (("cube_id", "other"), ("firmware_elf_sha256", "c" * 64),
                             ("running_slot", "ota_1"), ("equipment_revision", True),
                             ("configured_equipment_count", 3), ("automatic_rule_count", 4)):
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "changed during recording: " + field):
                compare_reports(capture(), capture(second_sample={field: value}))

    def test_memory_minima_follow_uptime_order_within_one_boot(self):
        def observed(uptime, **metrics):
            report = capture()
            report["controller_uptime"].update(first_s=uptime, last_s=uptime + 5)
            for key, value in metrics.items():
                report[key] = value
                report["memory_metric_sample_counts"][key] = report["samples"]
            return report

        for field in ("heap_low_water_min_bytes", "loop_stack_low_water_min_bytes", "psram_low_water_min_bytes"):
            early = observed(100, **{field: 900})
            late = observed(110, **{field: 920})
            for a, b in ((early, late), (late, early)):
                with self.subTest(field=field), self.assertRaisesRegex(ValueError, "low-water"):
                    compare_reports(a, b)
            late[field] = 800
            self.assertEqual(compare_reports(early, late)["uptime_relation"], "before_then_after")
            self.assertEqual(compare_reports(late, early)["uptime_relation"], "after_then_before")
            self.assertEqual(compare_reports(early, early)["uptime_relation"], "overlap_or_shared_second")
            late.update(boot_session_id="c" * 16)
            late[field] = 920
            self.assertEqual(compare_reports(early, late)["uptime_relation"], "different_boots")
        with self.assertRaisesRegex(ValueError, "free_heap"):
            compare_reports(observed(100, heap_low_water_min_bytes=4001), capture())

    def test_memory_delta_requires_all_samples_from_each_run(self):
        full = capture()
        partial = capture(second_sample={"free_heap": None})
        for before, after, counts in ((full, partial, (2, 1)), (partial, full, (1, 2))):
            metric = compare_reports(before, after)["metrics"]["free_heap_min_bytes"]
            self.assertEqual((metric["before_samples"], metric["after_samples"]), counts)
            self.assertEqual((metric["before"], metric["after"]), (4000, 4000))
            self.assertIsNone(metric["delta"])
        self.assertEqual(compare_reports(full, full)["metrics"]["free_heap_min_bytes"]["delta"], 0)

    def test_compares_history_peaks_only_when_the_new_captures_are_qualified(self):
        before = {**capture(), "history_capture_counts": {"delta": {"capture_count": 4}},
                  "history_capture_window_peak_us": 300}
        after = {**capture(), "history_capture_counts": {"delta": {"capture_count": 3}},
                 "history_capture_window_peak_us": 200}
        peak = compare_reports(before, after)["metrics"]["history_capture_window_peak_us"]
        self.assertEqual(peak, {"before": 300, "after": 200, "delta": -100, "before_captures": 4, "after_captures": 3})
        incomplete = {**after, "history_capture_window_peak_us": None}
        self.assertIsNone(compare_reports(before, incomplete)["metrics"]["history_capture_window_peak_us"]["delta"])

    def test_http_delta_requires_coverage_per_metric_and_route(self):
        after = capture(second_sample={"bytes": None}, extra_reads=[
            {"type": "history_request", "route": "weekly", "elapsed_s": 2, "status": 200, "bytes": 33}])
        result = compare_reports(capture(), after)
        self.assertIsNone(result["metrics"]["status_response_peak_bytes"]["delta"])
        self.assertEqual(result["metrics"]["status_read_peak_ms"]["delta"], 0)
        weekly = result["workloads"]["history/weekly"]
        self.assertIsNone(weekly["read_peaks_ms"]["delta"])
        self.assertEqual(weekly["response_peaks_bytes"]["delta"], 8)

    def test_optional_mqtt_state_requires_evidence_in_both_captures(self):
        offline = capture()
        self.assertEqual(compare_reports(offline, offline, "disconnected")["runs"]["after"]["mqtt_disconnected_samples"], 2)
        for value in (True, None, 0):
            mixed = capture(second_sample={"mqtt_connected": value})
            for pair in ((mixed, offline), (offline, mixed)):
                with self.subTest(value=value), self.assertRaisesRegex(ValueError, "MQTT disconnected"):
                    compare_reports(*pair, mqtt_state="disconnected")
        with self.assertRaisesRegex(ValueError, "MQTT connected"):
            compare_reports(offline, offline, "connected")


if __name__ == "__main__":
    unittest.main()
