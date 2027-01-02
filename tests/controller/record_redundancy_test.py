"""Exercise pinned physical redundancy captures against a loopback controller."""

import argparse
import copy
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import record_redundancy as recorder


SOURCES = ["SHT4x@ch0/0x44", "SHT4x@ch1/0x44"]
BOOT = "01" * 8
FIXTURE = {"format": "grova-redundancy-v1", "cube_id": "grova-core-test", "interval_s": 5, "planned_samples": 8,
           "policy": {"signal": "climate.temperature_c", "sources": SOURCES, "quorum": 1, "max_spread": 2}}


def preview(state, boot=BOOT):
    valid = 0 if state == "below_quorum" else 1 if state == "fallback" else 2
    rows = [{"source": s, "quality": "OK", "age_ms": 50, "value": 20} for s in SOURCES]
    for index in range(2 - valid):
        rows[index] = {"source": SOURCES[index], "quality": "MISSING"}
    body = {"cube_id": FIXTURE["cube_id"], "boot_session_id": boot, "signal": FIXTURE["policy"]["signal"],
            "quorum": 1, "valid_sources": valid, "observations": rows, "state": state}
    if valid:
        body.update(selected_source=SOURCES[0 if valid == 2 else 1], value=20, spread=0, sample_skew_ms=0)
    return body


def replay(*replies, gap_at=None):
    rows = [FIXTURE]
    for seq, reply in enumerate(replies, 1):
        elapsed = seq * 5 + (15 if gap_at and seq >= gap_at else 0)
        row = {"sequence": seq, "elapsed_s": elapsed}
        if reply is None:
            row["error"] = "timeout"
        else:
            row["preview"] = reply
        rows.append(row)
    return recorder.replay(iter(map(json.dumps, rows)))


class CaptureClock:
    """Advance the recorder's sample clock independently of host scheduling."""

    def __init__(self):
        self.now = 0.0

    def monotonic(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


class BenchTest(unittest.TestCase):
    def test_unreachable_quorum_is_readable_but_cannot_start_recording(self):
        fixture = {**FIXTURE, "policy": {**FIXTURE["policy"], "sources": ["mqtt/a", "mqtt/b"]}}
        recorder.validate_fixture(fixture)
        with self.assertRaisesRegex(ValueError, "known sample times"):
            recorder.record(None, fixture)

    def test_selected_recovery_checks_every_observation_and_accepts_legacy_replay(self):
        fixture = {**FIXTURE, "format": "grova-running-rule-v1", "planned_samples": 4,
                   "rule": {"slot": "FAN1", "priority": 2, "revision": 4}}
        rows = [fixture]
        for seq, state in enumerate(("primary", "fallback", "fallback", "primary"), 1):
            primary = state == "primary"
            percent = 40 if primary else 80
            rule = {"cube_id": fixture["cube_id"], "boot_session_id": BOOT, "slot": "FAN1", "priority": 2,
                    "revision": 4, "policy": fixture["policy"], "source": SOURCES[0], "signal": fixture["policy"]["signal"],
                    "execution_block": "NONE", "evaluated_at_ms": seq*1000, "evaluated_age_ms": 0,
                    "selection_reason": state, "primary_quality": "OK" if primary else "STALE",
                    "selected_source": SOURCES[0 if primary else 1],
                    "arbitration": {"selected": True, "winning_rule": 1, "requested_percent": percent, "demand_percent": percent}}
            rows.append({"sequence": seq, "elapsed_s": seq, "rule": rule})
        def cycle(records):
            return recorder.replay(iter(map(json.dumps, records)))["failover_recoveries"][0]
        self.assertTrue(cycle(rows)["selected_at_every_observation"])
        for seq in range(1, len(rows)):
            competing = copy.deepcopy(rows)
            competing[seq]["rule"]["arbitration"].update(selected=False, winning_rule=0, demand_percent=90)
            self.assertFalse(cycle(competing)["selected_at_every_observation"])
        legacy = copy.deepcopy(rows)
        del legacy[2]["rule"]["arbitration"]
        self.assertFalse(cycle(legacy)["selected_at_every_observation"])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "run.jsonl"
            for records, result in ((rows, 0), (legacy, 1), (competing, 1)):
                path.write_text("\n".join(map(json.dumps, records)), encoding="utf-8")
                command = [sys.executable, recorder.__file__, "report", path, "--require-selected-recovery"]
                proc = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual(proc.returncode, result, proc.stderr)
        rows[1]["rule"]["arbitration"]["selected"] = 1
        with self.assertRaisesRegex(ValueError, "arbitration"):
            cycle(rows)

    def test_rule_capture_requires_running_assigned_rule(self):
        fixture = {**FIXTURE, "format": "grova-running-rule-v1", "rule": {"slot": "dev3", "priority": 1, "revision": 7},
                   "planned_samples": 3, "interval_s": 0.05}
        rule = {"source": SOURCES[0], "signal": fixture["policy"]["signal"], "source_policy": fixture["policy"]}
        def snapshot(state, tick):
            primary = state == "primary"
            sample = {"source": SOURCES[0], "signal": rule["signal"], "priority": 1,
                      "primary_quality": "OK" if primary else "STALE", "selection_reason": state,
                      "selected_source": SOURCES[0 if primary else 1]}
            device = {"id": "dev3", "mode": "automatic", "automation": {"rules": [rule]},
                      "automation_status": {"rules": [sample], "execution_block": "NONE", "evaluated_at_ms": tick,
                                            "evaluated_age_ms": 0}}
            return {"cube_id": fixture["cube_id"], "boot_session_id": BOOT, "rest_mode": {"enabled": False},
                    "equipment_revision": 7, "equipment": [device], "mqtt": {"host": "private"}}
        primary, fallback, returned = (snapshot(s, n) for n, s in enumerate(("primary", "fallback", "primary")))
        with tempfile.TemporaryDirectory() as root:
            args = argparse.Namespace(origin="http://fixture", output=Path(root) / "trace.jsonl")
            with patch.object(recorder, "time", CaptureClock()), \
                    patch.object(recorder, "get_status", side_effect=[primary, fallback, returned]) as reads:
                recorder.record(args, fixture)
            self.assertEqual(reads.call_count, 3)
            raw = args.output.read_text()
        self.assertNotIn("private", raw)
        result = recorder.replay(iter(raw.splitlines()))
        self.assertEqual(len(result["failover_recoveries"]), 1)
        self.assertEqual(result["events"][1]["primary_quality"], "STALE")
        def replay_ticks(ticks):
            rows = [json.loads(line) for line in raw.splitlines()]
            for row, tick in zip(rows[1:], ticks):
                row["rule"]["evaluated_at_ms"] = tick
            return recorder.replay(iter(map(json.dumps, rows)))

        cycle, = replay_ticks([2**32 - 8, 4, 15])["failover_recoveries"]
        self.assertEqual(cycle["fallback_evaluation_window_ms"], [2**32 - 8, 4])
        self.assertEqual(cycle["recovery_evaluation_window_ms"], [4, 15])
        for ticks in ([10, 9, 12], [10, 10, 12], [9, 10, 10], [1, 1 + 2**31, 2]):
            unordered = replay_ticks(ticks)
            self.assertFalse(unordered["failover_recoveries"])
            self.assertIn("evaluation_order_uncertain", [event["kind"] for event in unordered["events"]])
        device = primary["equipment"][0]
        for invalid in ({**primary, "rest_mode": {"enabled": True}}, {**primary, "equipment_revision": 8},
                        {**primary, "equipment": [device, device]}, {**primary, "equipment": [{**device, "mode": "manual"}]}):
            with self.assertRaises(ValueError):
                recorder.running_evidence(invalid, fixture)
        sample = recorder.running_evidence(primary, fixture)
        for change in ({"execution_block": "PAUSE"}, {"evaluated_age_ms": 100}, {"priority": True},
                       {"policy": {**fixture["policy"], "quorum": True}}, {"selected_source": SOURCES[1]},
                       {"selection_reason": "fallback"}, {"primary_quality": "STALE"}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                recorder.running_decision({**sample, **change}, fixture)

    def test_fallback_distinguishes_skipped_sources_and_unknown_sample_time(self):
        third = "SHT4x@ch2/0x44"
        fixture = {**FIXTURE, "policy": {**FIXTURE["policy"], "sources": [*SOURCES, third]}}
        fallback = preview("fallback")
        fallback["observations"] = [
            {"source": SOURCES[0], "quality": "STALE", "age_ms": 11000},
            {"source": SOURCES[1], "quality": "OK", "timing": "unknown_sample_time", "age_upper_bound_ms": 200},
            {**fallback["observations"][1], "source": third}]
        fallback["selected_source"] = third
        rows = [fixture, {"sequence": 1, "elapsed_s": 0, "preview": fallback},
                {"sequence": 2, "elapsed_s": 5, "error": "timeout"},
                {"sequence": 3, "elapsed_s": 10, "preview": fallback}]
        report = recorder.replay(iter(map(json.dumps, rows)))
        self.assertEqual(report["fallback_skips_by_source"], {
            SOURCES[0]: {"STALE": 2}, SOURCES[1]: {"unknown_sample_time": 2}})
        for invalid in ({"age_ms": 100}, {"value": 20}, {"age_upper_bound_ms": True},
                        {"age_upper_bound_ms": 0xffffffff}, {"timing": "other"}):
            bad = copy.deepcopy(fallback)
            bad["observations"][1].update(invalid)
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "timing"):
                recorder.decision(bad, fixture)

    def test_source_skew_preserves_boundary_and_omits_single_source_decisions(self):
        primary = preview("primary")
        primary["observations"][1]["age_ms"] += 2000
        primary.pop("sample_skew_ms")  # Older capture with only the source ages.
        rejected = copy.deepcopy(primary)
        rejected["observations"][1]["age_ms"] += 1
        rejected.update(state="sample_skew", sample_skew_ms=2001)
        del rejected["selected_source"], rejected["value"]
        result = replay(primary, rejected, preview("primary"), preview("fallback"), None)
        self.assertEqual(result["fresh_source_skew_ms_by_state"], {
            "primary": {"count": 2, "min": 0, "max": 2000},
            "sample_skew": {"count": 1, "min": 2001, "max": 2001}})
        for value in (2000, None, True):
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, "reported|Reported"):
                replay({**rejected, "sample_skew_ms": value})

    def test_count_only_uninterrupted_cycles(self):
        p, f, q = map(preview, ("primary", "fallback", "below_quorum"))
        report = replay(p, f, f, p, q, None, f, p)
        self.assertTrue(report["complete"])
        self.assertEqual(report["states"], {"primary": 3, "fallback": 3, "below_quorum": 1})
        self.assertEqual(report["unavailable"], 1)
        self.assertEqual(report["failover_recoveries"], [
            {"boot_session_id": BOOT, "fallback_sequence": 2, "recovery_sequence": 4,
             "last_primary_elapsed_s": 5, "first_fallback_elapsed_s": 10,
             "last_fallback_elapsed_s": 15, "recovery_elapsed_s": 20}])
        self.assertEqual([e["kind"] for e in report["events"]],
                         ["baseline", "transition", "transition", "transition", "unavailable", "baseline", "transition"])
        for report in [replay(p, f, p, gap_at=3), replay(p, f, None, p),
                       replay(p, f, q, p), replay(p, f, preview("primary", "12" * 8))]:
            self.assertFalse(report["complete"])
            self.assertFalse(report["failover_recoveries"])
        self.assertEqual(replay(p, preview("fallback", "12" * 8))["events"][1]["kind"], "boot_changed")

    def test_recovery_reports_recorded_times_at_irregular_cadence(self):
        rows = [FIXTURE]
        states = ("primary", "primary", "fallback", "primary", "fallback", "fallback", "primary")
        times = (0, 4.2, 10.6, 15.1, 21.9, 27, 34.7)
        for seq, (elapsed, state) in enumerate(zip(times, states), 1):
            rows.append({"sequence": seq, "elapsed_s": elapsed, "preview": preview(state)})
        cycles = recorder.replay(iter(map(json.dumps, rows)))["failover_recoveries"]
        self.assertEqual([(c["last_primary_elapsed_s"], c["first_fallback_elapsed_s"],
                           c["last_fallback_elapsed_s"], c["recovery_elapsed_s"]) for c in cycles],
                         [(4.2, 10.6, 10.6, 15.1), (15.1, 21.9, 27, 34.7)])

    def test_slow_preview_bounds_fallback_and_recovery_observations(self):
        rows = [FIXTURE]
        for i, (state, start, end) in enumerate((("primary", 0, 2), ("fallback", 5, 9.9),
                                                 ("primary", 10, 14)), 1):
            rows.append({"sequence": i, "elapsed_s": start, "request_end_elapsed_s": end, "preview": preview(state)})
        def report():
            return recorder.replay(iter(map(json.dumps, rows)))
        cycle, = report()["failover_recoveries"]
        self.assertEqual((cycle["last_primary_elapsed_s"], cycle["first_fallback_request_end_s"]), (0, 9.9))
        self.assertEqual((cycle["last_fallback_elapsed_s"], cycle["recovery_request_end_s"]), (5, 14))
        self.assertEqual(report()["events"][-1]["request_end_elapsed_s"], 14)
        for invalid in (4.9, 10.1, None, True):
            rows[2]["request_end_elapsed_s"] = invalid
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "observation"):
                report()

    def test_slow_recovery_response_breaks_only_the_uncertain_cycle(self):
        states = ("primary", "fallback", "primary", "fallback", "primary")
        rows = [{**FIXTURE, "planned_samples": len(states)}]
        for i, (state, start, end) in enumerate(zip(states, (0, 5, 10, 16, 21), (0, 5, 15, 16, 21)), 1):
            rows.append({"sequence": i, "elapsed_s": start, "request_end_elapsed_s": end, "preview": preview(state)})
        def report():
            return recorder.replay(iter(map(json.dumps, rows)))
        self.assertEqual([c["recovery_sequence"] for c in report()["failover_recoveries"]], [3, 5])
        rows[3]["request_end_elapsed_s"] = 15.001
        result = report()
        self.assertEqual([c["recovery_sequence"] for c in result["failover_recoveries"]], [5])
        self.assertEqual([e["kind"] for e in result["events"] if e["sequence"] == 3],
                         ["observation_timing_uncertain", "baseline"])
        self.assertEqual(result["states"], {"primary": 3, "fallback": 2})

    def test_switching_between_reserves_preserves_one_recovery(self):
        sources = [*SOURCES, "SHT4x@ch2/0x44"]
        fixture = {**FIXTURE, "planned_samples": 6, "policy": {**FIXTURE["policy"], "sources": sources}}
        rows = [fixture]
        for seq, chosen in enumerate((0, 1, 2, 2, 1, 0), 1):
            observations = [{"source": source, "quality": "MISSING"} if i < chosen else
                            {"source": source, "quality": "OK", "value": 20, "age_ms": 100}
                            for i, source in enumerate(sources)]
            sample = {**preview("primary" if chosen == 0 else "fallback"),
                      "selected_source": sources[chosen], "valid_sources": len(sources) - chosen,
                      "observations": observations}
            rows.append({"sequence": seq, "elapsed_s": 5 * seq, "preview": sample})
        report = recorder.replay(iter(map(json.dumps, rows)))
        self.assertTrue(report["complete"])
        self.assertEqual([(event["sequence"], event["previous_source"], event["selected_source"])
                          for event in report["events"] if event["kind"] == "transition"],
                         [(2, sources[0], sources[1]), (3, sources[1], sources[2]),
                          (5, sources[2], sources[1]), (6, sources[1], sources[0])])
        self.assertEqual([(cycle["fallback_sequence"], cycle["recovery_sequence"])
                          for cycle in report["failover_recoveries"]], [(2, 6)])
        self.assertEqual(report["fallback_skips_by_source"],
                         {sources[0]: {"MISSING": 4}, sources[1]: {"MISSING": 2}})

    def test_replay_requires_the_selected_source_value(self):
        for state in ("primary", "fallback"):
            sample = preview(state)
            selected = next(row for row in sample["observations"] if row["source"] == sample["selected_source"])
            selected["value"] = sample["value"] = 0
            if state == "primary":
                sample["observations"][1]["value"] = sample["spread"] = 1
            self.assertEqual(replay(sample)["states"], {state: 1})
            for wrong in (1, False, "0", None):
                with self.subTest(state=state, wrong=wrong), self.assertRaisesRegex(ValueError, "Selected value"):
                    replay({**sample, "value": wrong})
        for state in ("below_quorum", "sample_skew", "disagreement"):
            sample = preview("below_quorum" if state == "below_quorum" else "primary")
            if state == "sample_skew":
                sample["observations"][1]["age_ms"] += 2001
                sample["sample_skew_ms"] = 2001
            if state == "disagreement":
                sample["observations"][1]["value"] += 3
                sample["spread"] = 3
            sample.pop("selected_source", None)
            with self.subTest(state=state), self.assertRaisesRegex(ValueError, "without a source"):
                replay({**sample, "state": state, "value": 0})
        for limit in (2001, True, None):
            with self.subTest(limit=limit), self.assertRaisesRegex(ValueError, "skew limit"):
                replay({**preview("primary"), "max_sample_skew_ms": limit})

    def test_replay_checks_spread_across_rounded_observations(self):
        sample = preview("primary")
        sample["value"] = sample["observations"][0]["value"] = 24.56789
        sample["observations"][1]["value"] = 24.5679
        sample["spread"] = 0.000007629395
        self.assertEqual(replay(sample)["states"], {"primary": 1})
        for sample, spread in ((sample, 1.2), (preview("fallback"), 1e-12), (preview("below_quorum"), 0)):
            with self.subTest(spread=spread), self.assertRaisesRegex(ValueError, "spread"):
                replay({**sample, "spread": spread})

    def test_fixture_validation(self):
        for key, value in [("cube_id", "wrong"), ("quorum", True), ("signal", "unknown"),
                           ("boot_session_id", ""), ("valid_sources", 0), ("selected_source", SOURCES[1]),
                           ("observations", list(reversed(preview("primary")["observations"])))]:
            bad = preview("primary")
            bad[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                replay(bad)
        with self.assertRaises(ValueError):
            replay(*[preview("primary")] * 9)

    def test_serial_boundaries_survive_disconnect_but_detect_replacement(self):
        fixture = {**FIXTURE, "record_serials": True, "planned_samples": 3, "interval_s": 0.1}
        def inventory():
            return {"version": 1, "cube_id": FIXTURE["cube_id"], "boot_session_id": BOOT,
                    "items": [{"source": source, "serial_hex": f"{i + 1:08X}", "replacements_since_boot": 0,
                               "reference_readings": ["unrelated"]} for i, source in enumerate(SOURCES)]}
        with tempfile.TemporaryDirectory() as root:
            args = argparse.Namespace(origin="http://unused", output=Path(root) / "trace.jsonl")
            sequence = [inventory(), preview("primary"), preview("fallback"), preview("primary"), inventory()]
            with patch.object(recorder, "time", CaptureClock()), \
                    patch.object(recorder, "request_json", side_effect=sequence) as fetch:
                recorder.record(args, fixture)
            self.assertEqual([call.args[1] for call in fetch.call_args_list],
                             [recorder.SENSOR_DESCRIPTORS_PATH] + [recorder.REDUNDANCY_PREVIEW_PATH] * 3 + [recorder.SENSOR_DESCRIPTORS_PATH])
            rows = [json.loads(line) for line in args.output.read_text().splitlines()]
        def check():
            return recorder.replay(iter(map(json.dumps, rows)))["serial_check"]
        self.assertTrue(check()["stable"])
        self.assertNotIn("reference_readings", rows[1]["descriptors_before"]["items"][0])
        for key, value in [("serial_hex", "AABBCCDD"), ("replacements_since_boot", 2),
                           ("replacements_since_boot", 0xffffffff), ("serial_hex", "00000002")]:
            rows[-1]["descriptors_after"] = inventory()
            rows[-1]["descriptors_after"]["items"][0][key] = value
            self.assertFalse(check()["stable"])
        rows[-1]["descriptors_after"] = inventory()
        rows[-1]["descriptors_after"]["boot_session_id"] = "cd" * 8
        self.assertFalse(check()["stable"])
        del rows[-1]["descriptors_after"]
        self.assertFalse(check()["stable"])
        self.assertFalse(recorder.replay(iter(map(json.dumps, rows[:-1])))["serial_check"]["stable"])

    def test_capture_transport_and_exclusive_file(self):
        calls = []
        clock = CaptureClock()

        class Controller(BaseHTTPRequestHandler):
            def log_message(self, *_):
                pass

            def do_POST(self):
                calls.append((self.path, self.headers["Origin"], json.loads(self.rfile.read(int(self.headers["Content-Length"])))))
                body = preview("primary" if len(calls) in (1, 3) else "fallback")
                if len(calls) == 4:
                    body["cube_id"] = "wrong"
                clock.sleep(0.01)  # Simulate 10 ms of service before returning the real HTTP response.
                wire = json.dumps(body).encode()
                self.send_response(200)
                self.send_header("Content-Length", str(len(wire)))
                self.end_headers()
                self.wfile.write(wire)

        with HTTPServer(("127.0.0.1", 0), Controller) as server, tempfile.TemporaryDirectory() as root:
            worker = threading.Thread(target=server.serve_forever)
            worker.start()
            try:
                origin = f"http://127.0.0.1:{server.server_port}"
                args = argparse.Namespace(origin=origin, output=Path(root) / "bench.jsonl")
                fixture = copy.deepcopy(FIXTURE)
                fixture.update(planned_samples=4, interval_s=0.1)
                with patch.object(recorder, "time", clock):
                    recorder.record(args, fixture)
                with args.output.open() as stream:
                    report = recorder.replay(iter(stream))
                self.assertTrue(report["complete"])
                self.assertEqual(len(report["failover_recoveries"]), 1)
                cycle = report["failover_recoveries"][0]
                self.assertEqual((cycle["recovery_elapsed_s"], cycle["recovery_request_end_s"]), (0.2, 0.21))
                self.assertEqual(report["events"][-1]["request_end_elapsed_s"], 0.31)
                self.assertEqual(report["unavailable"], 1)
                self.assertEqual(calls, [(recorder.REDUNDANCY_PREVIEW_PATH, origin, fixture["policy"])] * 4)
                with self.assertRaises(FileExistsError):
                    recorder.record(args, fixture)
            finally:
                server.shutdown()
                worker.join()


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--native-trace":
        snapshots = [json.loads(line) for line in Path(sys.argv[2]).read_text(encoding="utf-8").splitlines()]
        first = snapshots[0]
        fixture = {**FIXTURE, "format": "grova-running-rule-v1", "cube_id": first["cube_id"], "planned_samples": 6,
                   "rule": {"slot": "FAN1", "priority": 1, "revision": first["equipment_revision"]},
                   "policy": {**FIXTURE["policy"], "max_spread": 5}}
        rows = [{"sequence": n, "elapsed_s": n * 5, "rule": recorder.running_evidence(status, fixture)}
                for n, status in enumerate(snapshots[:6], 1)]
        report = recorder.replay(iter(map(json.dumps, [fixture, *rows])))
        case = unittest.TestCase()
        case.assertTrue(report["complete"])
        case.assertEqual(report["states"], {"primary": 3, "fallback": 2, "below_quorum": 1})
        case.assertEqual(len(report["failover_recoveries"]), 1)
        case.assertTrue(report["failover_recoveries"][0]["selected_at_every_observation"])
        case.assertEqual([r["rule"]["arbitration"]["demand_percent"] for r in rows], [50, 100, 100, 50, 0, 50])
        case.assertEqual(len(snapshots), 8)
        for status in snapshots[6:]:
            with case.assertRaisesRegex(ValueError, "identity or assigned policy"):
                recorder.running_evidence(status, fixture)
        print("Pinned running-rule capture and replay passed against native Founder status")
    else:
        unittest.main()

