"""Reconcile a Board 2 PERF-003 run or check a pinned interim snapshot without qualifying it."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from firmware_image import verify_ota_image
from soak_metrics import GapWindow, status_failure_delta, status_write_failure, workload_send_counts
from soak_schema import (UINT32_MAX, parse_controller_json, parse_timestamp, same_controller_boot,
                         uint32_fields, wall_elapsed)


# The archived 30 s comparison predates planned gaps and equipment digest pins.
HISTORICAL_310_SHA256 = "ab624fe264f299594c9293a999605e0e2d390a44086f3350e3d72a43000fd091"
LONG_STAGES = {"72h": 72 * 3600, "7d": 7 * 86400, "30d": 30 * 86400}
BOARD = "grova-core-7C4FADB7F400"
HISTORY = ("live", "daily", "weekly", "monthly", "summary")
SNAPSHOTS = ("events", "signals", "equipment_configuration", "virtual_sensor_configuration")
REQUIRED_SENSORS = ("SCD41@ch2/0x62", "SHT4x@ch3/0x44")
SELECTED_HISTORY = (*HISTORY, "sensor_series")
SELECTED_SERIES = ("SHT4x@ch3/0x44", "climate.temperature_c")
STATUS_INTERVAL_S = 27
MAX_STATUS_GAP_S = 45
MAX_ROUTE_GAP_S = 300


def verify_fields(server, replay, path="report"):
    if isinstance(server, dict) and isinstance(replay, dict):
        for key, value in server.items():
            if key not in replay:
                raise ValueError(f"Missing replay field {path}.{key}")
            verify_fields(value, replay[key], f"{path}.{key}")
    elif isinstance(server, list) and isinstance(replay, list) and len(server) == len(replay):
        for index, (left, right) in enumerate(zip(server, replay)):
            verify_fields(left, right, f"{path}[{index}]")
    elif type(server) is not type(replay) or server != replay:
        raise ValueError(f"Server and replay disagree at {path}")


def failed_gates(replay, gates):
    failed_checks = {}
    for key in sorted(gates):
        check = replay[key]
        if check is False or isinstance(check, dict) and check.get("passed") is False:
            failed_checks[key] = check
        elif isinstance(check, dict):
            failed = {name: row for name, row in check.items() if isinstance(row, dict) and row.get("passed") is False}
            if failed:
                failed_checks[key] = failed
    return failed_checks


def reconcile(server, result, replay, replay_exit):
    if not all(isinstance(doc, dict) for doc in (result, server, replay)):
        raise ValueError("Expected report and result objects")
    aborted = replay.get("terminal_record") == "aborted"
    abort = {}
    if aborted:
        reason = replay.get("abort_reason")
        required = {"terminal_record": "aborted", "abort_reason": reason,
                    "completion_failure": "recording_aborted", "complete": False, "finished_at_utc": None,
                    "min_valid_sensors": len(REQUIRED_SENSORS)}
        verify_fields(required, server, "report")
        if replay_exit != 1 or "finished_utc" not in result or "last_record_at_utc" not in server:
            raise ValueError("Expected failed replay and dated result for aborted capture")
        abort = {"abort_reason": reason, "min_valid_sensors": len(REQUIRED_SENSORS)}
        if reason == "inventory_below_requirement":
            count = replay.get("abort_valid_sensor_count")
            if type(count) is not int or not 0 <= count < len(REQUIRED_SENSORS):
                raise ValueError("Invalid sensor count at abort")
            abort["abort_valid_sensor_count"] = count
        elif reason == "required_sensor_source_unavailable":
            missing = replay.get("abort_missing_sources")
            if (not isinstance(missing, list) or not missing or any(name not in REQUIRED_SENSORS for name in missing)
                    or len(set(missing)) != len(missing)):
                raise ValueError("Invalid commissioned sensor list at abort")
            abort["abort_missing_sources"] = missing
        else:
            raise ValueError("Unsupported abort reason")
        if "sensor_stop" in replay:
            # The local replay validates diagnostic fields against the raw run plan.
            stop = replay["sensor_stop"]
            if (not isinstance(stop, dict) or not isinstance(stop.get("required_sources"), dict)
                    or stop["required_sources"].keys() != set(REQUIRED_SENSORS)):
                raise ValueError("Expected both commissioned sources in stop diagnostics")
            abort["sensor_stop"] = stop
    elif replay.get("terminal_record") != "finished" or replay.get("completion_failure") is not None:
        raise ValueError("Raw capture needs a valid finished record")
    # A newer reader may add diagnostics. Every original field and every acceptance gate must agree.
    gates = {key for key in replay if key.endswith(("_check", "_checks", "_passed"))}
    if gates.difference(server):
        raise ValueError("Server report is missing acceptance gates: " + ", ".join(sorted(gates.difference(server))))
    for key in ("terminal_record", "completion_failure", "firmware", "firmware_elf_sha256", "boot_session_id",
                "cube_id", "samples", "errors", "uptime_discontinuities", "unhealthy_samples", "recorded_duration_s",
                "max_sample_gap_s", "max_wall_clock_gap_s", "max_workload_route_gaps_s", "http_body_length_failures",
                "loop_stack_low_water_min_bytes", "history_workload", "snapshot_workload"):
        if key not in server:
            raise ValueError(f"Missing server evidence: {key}")
    verify_fields(server, replay)
    timestamps = {}
    if "finished_utc" in result:
        time_key = "last_record_at_utc" if aborted else "finished_at_utc"
        capture_finish = parse_timestamp(replay.get(time_key))
        receipt_finish = parse_timestamp(result["finished_utc"])
        if capture_finish is None or receipt_finish is None:
            raise ValueError("Expected dated capture and result completion times with timezone")
        if receipt_finish < capture_finish:
            raise ValueError("Result completion predates the finished raw capture")
        timestamps = {time_key: replay[time_key], "result_finished_utc": result["finished_utc"]}
    for key in gates | {"max_workload_route_gaps_s"}:
        verify_fields(replay[key], server[key], key)
    workloads = {}
    for key in ("history_workload", "snapshot_workload"):
        attempts, errors = replay[key]["requests"], replay[key]["errors"]
        verify_fields({"requests": attempts, "errors": errors}, server[key], key)
        workloads[key] = {"successful": attempts - errors, "failed": errors}
    short_bodies = {route: row["count"] for route, row in replay["http_body_length_failures"].items()}
    for route, count in short_bodies.items():
        verify_fields({route: {"count": count}}, server["http_body_length_failures"], "http_body_length_failures")
    body_sizes = {}
    for route, row in server["http_body_length_failures"].items():
        # Only publish byte measurements retained by both the server and the replay.
        sizes = {key: row[key] for key in ("measured", "min_received_bytes", "max_received_bytes", "max_shortfall_bytes")
                 if key in row}
        if sizes.get("measured") == 1 and all(type(sizes.get(key)) is int for key in
                                              ("min_received_bytes", "max_shortfall_bytes")):
            sizes["advertised_bytes"] = sizes["min_received_bytes"] + sizes["max_shortfall_bytes"]
        if sizes:
            body_sizes[route] = sizes
    workload_errors = sum(row["failed"] for row in workloads.values())
    client_summary = {}
    if server.get("alternating_status") is not None:
        transport = replay["alternating_status"]
        counts = {mode: {key: side[key] for key in ("attempts", "samples", "failures", "short_bodies")}
                  for mode, side in transport["modes"].items()}
        evidence = {"order_and_measurements_complete": transport["order_and_measurements_complete"], "modes": counts}
        verify_fields(evidence, server["alternating_status"], "alternating_status")
        client_summary["alternating_status"] = evidence
    if "http_client_failures" in server:
        failures = {}
        for route, row in replay["http_client_failures"].items():
            counts = {key: row[key] for key in ("failed_reads", "http_503", "failures_without_status")}
            verify_fields({route: counts}, server["http_client_failures"], "http_client_failures")
            if counts["failed_reads"]:
                failures[route] = counts
        client_summary["client_failures_by_route"] = failures
    recorder_exit = int(bool(workload_errors or replay["errors"] or replay["unhealthy_samples"] or replay["uptime_discontinuities"]))
    outcome = "FAIL" if recorder_exit or replay_exit else "PASS"
    if aborted:
        recorder_exit, outcome = 2, "BLOCKED"
    verify_fields({"result": outcome, "recorder_exit": recorder_exit, "report_exit": replay_exit}, result, "result")
    failed_checks = failed_gates(replay, gates)
    return {"artifacts_agree": True, "qualification": outcome, "firmware": replay["firmware"],
            "failed_checks": failed_checks, **abort, **timestamps, **client_summary,
            "samples": replay["samples"], "status_errors": replay["errors"],
            **workloads, "body_length_failures_by_route": short_bodies, "body_length_evidence_by_route": body_sizes,
            "max_sample_gap_s": replay["max_sample_gap_s"], "max_wall_clock_gap_s": replay["max_wall_clock_gap_s"],
            "replayed_gap_windows_s": {"started_at_utc": replay.get("started_at_utc"),
                                       "status_elapsed": replay.get("sample_gap_window_s"),
                                       "status_wall_clock": replay.get("wall_clock_gap_window_s"),
                                       "routes_elapsed": replay.get("workload_route_gap_windows_s")},
            "max_workload_route_gaps_s": replay["max_workload_route_gaps_s"],
            "loop_stack_low_water_min_bytes": replay["loop_stack_low_water_min_bytes"],
            "recorded_duration_s": replay["recorded_duration_s"], "recorder_exit": recorder_exit,
            "report_exit": replay_exit}


def gap_attempt(row):
    reason = row.get("reason", row.get("error"))
    expected, received = row.get("advertised_bytes"), row.get("received_bytes")
    interrupted = row.get("body_read_interrupted") is True
    if (reason == "body_length" or interrupted) and type(expected) is int and type(received) is int and 0 <= received < expected:
        observed = "incomplete_body"
    elif interrupted:
        observed = "body_read_interrupted"
    elif type(row.get("status")) is int:
        observed = "http_status_recorded"
    else:
        observed = "no_http_status_recorded"
    return {"observation": observed, "reason": reason, **{key: row[key] for key in
            ("at", "elapsed_s", "read_ms", "status", "advertised_bytes", "received_bytes", "body_read_interrupted", "transport_error")
            if key in row}}


def counter_window(before, after, route):
    if not same_controller_boot(before, after):
        return None
    evidence = {"from_elapsed_s": before.get("elapsed_s"), "to_elapsed_s": after.get("elapsed_s"),
                "boot_session_id": after["boot_session_id"]}
    if route == "status":
        delta = status_failure_delta(before, after)
        if delta is None:
            return None
        evidence["send_failure_delta"] = delta
        old, new = (uint32_fields(row.get("status_http_timing"), ("response_count",)) for row in (before, after))
        if old and new and old["response_count"] <= new["response_count"] < UINT32_MAX:
            evidence["response_delta"] = new["response_count"] - old["response_count"]
        if delta == 1:
            detail = status_write_failure(after.get("last_status_write_failure"))
            if detail:
                evidence["firmware_write_failure"] = detail
        return evidence
    group, name = route.split("/", 1)
    old, new = (workload_send_counts(row, group, name) for row in (before, after))
    if old is None or new is None or any(not a <= b < UINT32_MAX for a, b in zip(old, new)):
        return None
    return {**evidence, "response_delta": new[0] - old[0], "send_failure_delta": new[1] - old[1]}


def explain_gaps(raw, result):
    """Drill into the widest failing window on each timebase with bounded storage."""
    windows = result["replayed_gap_windows_s"]
    started = parse_timestamp(windows["started_at_utc"])
    candidates = [("status_elapsed", "status", windows["status_elapsed"], 45),
                  ("status_wall_clock", "status", windows["status_wall_clock"], 45)]
    candidates.extend((key, key, bounds, 300) for key, bounds in (windows["routes_elapsed"] or {}).items())
    reports = {name: {"route": route, "bounds_s": bounds, "limit_s": limit,
                      "failed_attempts": 0, "untimed_route_errors": 0, "examples": []}
               for name, route, bounds, limit in candidates if bounds and round(bounds[1] - bounds[0], 2) > limit}
    if not reports:
        return reports
    # Include failed attempts on the same timeline as the successful-read gate.
    # This is diagnostic only. An absent log entry cannot prove a request was sent.
    timelines = {name: GapWindow() for name in reports}
    finishes = {}
    for report in reports.values():
        report["whole_run"] = {"logged_attempts": 0, "failure_observations": {}}
    before = None
    pending = []
    with raw.open(encoding="utf-8") as stream:
        for line in stream:
            row = parse_controller_json(line)
            kind = row.get("type")
            if kind == "finished":
                finishes = {"elapsed": row.get("elapsed_s"), "wall": wall_elapsed(row, started)}
                continue
            if kind == "sample":
                for route, attempt in pending:
                    pair = counter_window(before, row, route)
                    if pair is not None:
                        attempt["counter_window"] = pair
                pending.clear()
                before = row
            if kind in ("sample", "error"):
                route = "status"
                success = kind == "sample"
            elif kind in ("history_request", "snapshot_request"):
                success = ("error" not in row and row.get("status") == 200
                           and type(row.get("bytes")) is int and row["bytes"] > 0)
                route = f"{kind.removesuffix('_request')}/{row.get('route')}"
            else:
                continue
            for name, report in reports.items():
                if report["route"] != route:
                    continue
                at = wall_elapsed(row, started) if name == "status_wall_clock" else row.get("elapsed_s")
                timelines[name].record(at)
                whole = report["whole_run"]
                whole["logged_attempts"] += 1
                if success:
                    continue
                observations = whole["failure_observations"]
                attempt = gap_attempt(row)
                label = attempt["observation"]
                observations[label] = observations.get(label, 0) + 1
                low, high = report["bounds_s"]
                if type(at) not in (int, float):
                    report["untimed_route_errors"] += 1
                    continue
                if not low <= at <= high:
                    continue
                report["failed_attempts"] += 1
                if len(report["examples"]) < 16:
                    report["examples"].append(attempt)
                    pending.append((route, attempt))
    for name, timeline in timelines.items():
        finish = finishes.get("wall" if name == "status_wall_clock" else "elapsed")
        maximum = timeline.maximum(finish) if finish is not None else None
        whole = reports[name]["whole_run"]
        whole["max_logged_attempt_gap_s"] = maximum
        limit = reports[name]["limit_s"]
        whole["logged_attempt_gap_exceeds_limit"] = None if maximum is None else maximum > limit
    return reports


def verify_pretest(start, image):
    if not image.get("firmware_version") or start.get("firmware") != image["firmware_version"] or (
            start.get("expected_elf_sha256") != image["firmware_elf_sha256"]):
        raise ValueError("Pretest firmware version or ELF does not match the selected image")
    verify_rotation_plan(start, 2100)


def verify_rotation_plan(start, duration):
    verify_fields({"duration_s": duration, "interval_s": STATUS_INTERVAL_S, "status_encoding": "alternating"},
                  start, "start")
    sensors = start.get("required_sensor_sources")
    minimum = start.get("min_valid_sensors")
    if (type(minimum) is not int or minimum < len(REQUIRED_SENSORS) or not isinstance(sensors, list)
            or not all(source in sensors for source in REQUIRED_SENSORS)
            or start.get("require_zero_analog_setpoints") is not True):
        raise ValueError("Ten-route recording needs both commissioned sensors and the zero analog setpoint guard")
    digest = start.get("expected_equipment_sha256")
    if start.get("planned_route_gap_s") != MAX_ROUTE_GAP_S or not isinstance(digest, str) or len(digest) != 64 or any(
            c not in "0123456789abcdefABCDEF" for c in digest):
        raise ValueError("Expected planned 300 s route limit and pinned equipment digest")


def qualification_prefix(path):
    # Only complete records count. Never scan the growing qualification capture.
    digest = hashlib.sha256()
    with path.open("rb") as raw:
        rows = []
        for _ in range(2):
            line = raw.readline(128 * 1024 + 1)
            if len(line) > 128 * 1024 or not line.endswith(b"\n"):
                raise ValueError("Incomplete qualification start or first sample")
            row = parse_controller_json(line.decode("utf-8"))
            if not isinstance(row, dict):
                raise ValueError("Expected a qualification record")
            # Normalize CRLF from Windows copies, retaining every other byte.
            digest.update(line[:-1].removesuffix(b"\r") + b"\n")
            rows.append(row)
    return rows, digest.hexdigest()


def confirm_qualification_start(pretest, finished_at, path):
    (start, sample), digest = qualification_prefix(path)
    verify_rotation_plan(start, 86400)
    fields = ("type", "firmware", "expected_cube_id", "expected_boot_session_id", "expected_elf_sha256",
              "expected_slot", "expected_equipment_revision", "expected_equipment_sha256", "history_routes",
              "snapshot_routes", "history_series", "required_sensor_sources", "min_valid_sensors")
    verify_fields({key: pretest[key] for key in fields}, start, "qualification.start")
    verify_fields({"type": "sample", "cube_id": start["expected_cube_id"], "healthy": True, "paused": True,
                   "firmware_elf_sha256": start["expected_elf_sha256"], "running_slot": start["expected_slot"],
                   "boot_session_id": start["expected_boot_session_id"],
                   "equipment_revision": start["expected_equipment_revision"]}, sample, "qualification.first_sample")
    finished, started, observed = (parse_timestamp(value) for value in (finished_at, start.get("at"), sample.get("at")))
    if None in (finished, started, observed) or not finished <= started <= observed:
        raise ValueError("Qualification timestamps do not follow the completed pretest")
    return {"start_sha256": digest, "started_at": start["at"], "first_sample_at": sample["at"], "planned_duration_s": 86400,
            "firmware": start["firmware"], "boot_session_id": sample["boot_session_id"],
            "firmware_elf_sha256": sample["firmware_elf_sha256"]}


def recording_start(raw, expected_start_sha256):
    digest = None
    if expected_start_sha256 is not None:
        (start, _), digest = qualification_prefix(raw)
        if digest != expected_start_sha256.lower():
            raise ValueError("Recording does not match the pinned qualification start SHA-256")
    else:
        with raw.open(encoding="utf-8") as source:
            start = parse_controller_json(source.readline())
    if (not isinstance(start, dict) or start.get("type") != "start" or start.get("expected_cube_id") != BOARD or
            any(start.get(key) is None for key in ("expected_slot", "expected_boot_session_id",
                                                   "expected_equipment_revision", "expected_elf_sha256"))):
        raise ValueError("Expected a pinned Board 2 recording")
    return start, digest


def replay_capture(raw, start, duration, selected_series, *, interim=False):
    history = list(SELECTED_HISTORY if selected_series else HISTORY)
    if start.get("history_routes") != history or start.get("snapshot_routes") != list(SNAPSHOTS):
        raise ValueError("Recording does not match the selected Board 2 route rotation")
    stage = (["--interim", "--max-interim-age-s", "45"] if interim else
             ["--require-completed-recording", "--min-recorded-duration-s", str(duration)])
    args = ["--report", str(raw), *stage, "--cube-id", BOARD,
            *(arg for source in REQUIRED_SENSORS for arg in ("--require-sensor-source", source)),
            "--min-valid-sensors", "2", "--require-zero-analog-setpoints", "--require-recorded-pause",
            "--max-sample-gap-s", str(MAX_STATUS_GAP_S), "--max-wall-clock-gap-s", str(MAX_STATUS_GAP_S),
            "--max-workload-route-gap-s", str(MAX_ROUTE_GAP_S), "--min-heap-low-water-bytes", "131072",
            "--min-largest-heap-block-bytes", "98304", "--min-psram-low-water-bytes", "4194304",
            "--min-largest-psram-block-bytes", "4194304", "--min-loop-stack-low-water-bytes", "1024",
            "--require-no-http-unavailable"]
    if selected_series:
        if start.get("status_encoding") != "alternating":
            raise ValueError("Selected-series qualification requires alternating status encoding in the run plan")
        if start.get("history_series") != list(SELECTED_SERIES):
            raise ValueError("Unexpected Board 2 physical history series")
        args.extend(["--alternate-status-encoding", "--require-history-sample-ages",
                     "--require-no-route-send-failures", "history/sensor_series"])
    replay = subprocess.run([sys.executable, str(Path(__file__).with_name("record_soak.py")), *args],
                            capture_output=True, text=True)
    if replay.returncode not in (0, 1) or not replay.stdout.strip():
        raise ValueError("Local recorder could not replay the raw capture")
    return parse_controller_json(replay.stdout), replay.returncode


def check_interim_snapshot(raw, expected_start_sha256):
    """Check a local copy through its last record. Never issue a qualification verdict."""
    if not expected_start_sha256:
        raise ValueError("An interim snapshot requires the verified --expect-start-sha256")
    before = raw.stat()
    start, digest = recording_start(raw, expected_start_sha256)
    verify_rotation_plan(start, 86400)
    replay, code = replay_capture(raw, start, 86400, True, interim=True)
    after = raw.stat()
    if (before.st_ino, before.st_size, before.st_mtime_ns) != (after.st_ino, after.st_size, after.st_mtime_ns):
        raise ValueError("Recording changed during review. Use a separate snapshot file")
    if not isinstance(replay, dict) or "terminal_record" not in replay or replay["terminal_record"] is not None:
        raise ValueError("Interim review requires an open run. Use the full audit for terminal records")
    fields = ("firmware", "boot_session_id", "last_record_at_utc", "recorded_duration_s", "samples", "errors",
              "uptime_discontinuities", "valid_sensors_min", "max_sample_gap_s", "max_wall_clock_gap_s",
              "max_workload_route_gaps_s", "loop_stack_low_water_min_bytes", "interim_age_check")
    age = replay.get("interim_age_check")
    if (any(key not in replay for key in fields) or replay.get("complete") is not False or
            type(replay.get("interim_status_checks_passed")) is not bool or
            not isinstance(age, dict) or type(age.get("passed")) is not bool):
        raise ValueError("Missing interim evidence from the local recorder")
    # The normal status gate requires a completed recording. Its interim
    # counterpart evaluates the observed portion without predicting the rest.
    gates = {key for key in replay if key.endswith(("_check", "_checks", "_passed"))}
    gates.discard("status_checks_passed")
    failed = failed_gates(replay, gates)
    summary = {key: replay[key] for key in fields}
    return {"matched_start_sha256": digest, "interim_checks_passed": code == 0 and not failed,
            "failed_checks": failed, **summary}


def audit(directory, selected_series, pretest_image=None, long_stage=None, *, explain=False,
          qualification_start=None, historical_310=False, expected_start_sha256=None):
    if expected_start_sha256 is not None and (
            not selected_series or pretest_image is not None or historical_310 or long_stage is not None):
        raise ValueError("Start pin requires a completed --selected-series 24-hour recording")
    if historical_310 and (selected_series or pretest_image is not None or long_stage is not None):
        raise ValueError("Historical comparison cannot be used for qualification")
    if qualification_start is not None and pretest_image is None:
        raise ValueError("Qualification start confirmation requires the verified pretest image")
    # A recorder publishes these only at completion. Avoid replaying an active capture.
    report = parse_controller_json((directory / "report.json").read_text(encoding="utf-8"))
    recorded_result = parse_controller_json((directory / "result.json").read_text(encoding="utf-8"))
    if not isinstance(report, dict) or not isinstance(recorded_result, dict):
        raise ValueError("Expected report and result objects")
    raw = directory / "perf-003.jsonl"
    start, digest = recording_start(raw, expected_start_sha256)
    duration = 86400
    if pretest_image is not None:
        duration = 2100
        verify_pretest(start, verify_ota_image(pretest_image))
        selected_series = True
    elif long_stage is not None:
        duration = LONG_STAGES[long_stage]
        verify_rotation_plan(start, duration)
        selected_series = True
    elif start.get("duration_s") != 86400:
        raise ValueError("Expected a recording planned for the 24-hour Board 2 qualification")
    elif historical_310:
        with raw.open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != HISTORICAL_310_SHA256:
                raise ValueError("Expected the archived .310 comparison recording")
        selected_series = True
    elif selected_series:
        verify_rotation_plan(start, duration)
    replay, code = replay_capture(raw, start, duration, selected_series)
    result = reconcile(report, recorded_result, replay, code)
    if expected_start_sha256 is not None:
        result["matched_start_sha256"] = digest
    if explain:
        result["gap_attempt_evidence"] = explain_gaps(raw, result)
    if pretest_image is not None:
        result["pretest"] = result.pop("qualification")
        if qualification_start is not None and result["pretest"] == "PASS":
            result["qualification_start"] = confirm_qualification_start(start, result.get("result_finished_utc"), qualification_start)
    if historical_310:
        result["historical_comparison"] = result.pop("qualification")
        result["recording_sha256"] = HISTORICAL_310_SHA256
    if long_stage is not None:
        result["workload_stage"] = long_stage
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path, help="Completed run directory or copied JSONL file with --interim-snapshot")
    parser.add_argument("--selected-series", action="store_true",
                        help="Require the ten-route rotation with alternating status encodings")
    parser.add_argument("--explain-gaps", action="store_true",
                        help="Show whole-run attempt coverage and same-boot counters in each widest failing window")
    stage = parser.add_mutually_exclusive_group()
    stage.add_argument("--interim-snapshot", action="store_true",
                       help="Check a copy of an open 24-hour ten-route recording with a verified start pin")
    stage.add_argument("--historical-310", action="store_true",
                       help="Replay only the archived .310 comparison, without a qualification verdict")
    stage.add_argument("--long-stage", choices=LONG_STAGES,
                       help="Audit a completed long-duration ten-route recording at its planned duration")
    stage.add_argument("--pretest-image", type=Path, metavar="FIRMWARE.BIN",
                        help="Audit a 35-minute ten-route pretest against this verified application")
    parser.add_argument("--confirm-24h-start", type=Path, metavar="QUALIFICATION.jsonl",
                        help="With --pretest-image, check the subsequent start and first sample")
    parser.add_argument("--expect-start-sha256",
                        help="Require the two-record SHA-256 from the verified 24-hour handoff")
    args = parser.parse_args()
    try:
        if args.interim_snapshot:
            if args.confirm_24h_start or args.explain_gaps:
                parser.error("Use the completed audit for handoff or gap reconstruction")
            report = check_interim_snapshot(args.path, args.expect_start_sha256)
            print(json.dumps(report, indent=2))
            sys.exit(0 if report["interim_checks_passed"] else 1)
        report = audit(args.path, args.selected_series, args.pretest_image, args.long_stage, explain=args.explain_gaps,
                       qualification_start=args.confirm_24h_start, historical_310=args.historical_310,
                       expected_start_sha256=args.expect_start_sha256)
    except (ValueError, OSError) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))
    verdict = report.get("historical_comparison", report.get("pretest", report.get("qualification")))
    sys.exit({"PASS": 0, "FAIL": 1, "BLOCKED": 2}[verdict])
