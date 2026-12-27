"""Check the Founder development gate and audit saved Board 2 Action workloads offline."""

import argparse
import json
from pathlib import Path
from shutil import disk_usage

from audit_board2_soak import (BOARD, LONG_STAGES, MAX_ROUTE_GAP_S, MAX_STATUS_GAP_S, REQUIRED_SENSORS,
                               SELECTED_HISTORY, SELECTED_SERIES, SNAPSHOTS, STATUS_INTERVAL_S, audit)
from founder_matrix import ROADMAP, is_developed, parse_matrix
from soak_schema import IDENTITY_FIELDS, parse_timestamp


def preflight(text):
    matrix = parse_matrix(text)
    pending = sorted(key for key, row in matrix.items() if not is_developed(row))
    return {"scope": "founder_action_workloads", "cube_id": BOARD, "total": len(matrix),
            "developed": len(matrix) - len(pending), "pending": pending,
            "development_gate": "BLOCKED" if pending else "READY",
            "stages": {name: {"duration_s": seconds, "result": "NOT_SUBMITTED"}
                       for name, seconds in LONG_STAGES.items()},
            "workload_result": "NOT_EVALUATED"}


def prepare(text, *, storage=None, bytes_per_interval=None):
    """Estimate a sequential schedule and storage without reading recordings or starting a run."""
    report = preflight(text)
    if bytes_per_interval is not None and (type(bytes_per_interval) is not int or bytes_per_interval <= 0):
        raise ValueError("Estimate a positive whole number of bytes per recorder interval")
    count = len(SELECTED_HISTORY) + len(SNAPSHOTS)
    rotation = STATUS_INTERVAL_S * count
    issues = []
    if rotation >= MAX_ROUTE_GAP_S:
        issues.append("no_rotation_margin")
    plan = {
        "status_encoding": "alternating", "interval_s": STATUS_INTERVAL_S, "max_status_gap_s": MAX_STATUS_GAP_S,
        "history_routes": list(SELECTED_HISTORY), "snapshot_routes": list(SNAPSHOTS),
        "history_series": list(SELECTED_SERIES), "required_sensor_sources": list(REQUIRED_SENSORS),
        "min_valid_sensors": len(REQUIRED_SENSORS), "require_zero_analog_setpoints": True,
        "require_recorded_pause": True, "require_history_sample_ages": True,
        "required_recording_fields": ["firmware", *(field.header for field in IDENTITY_FIELDS.values()),
                                      "expected_equipment_sha256"],
        "planned_route_gap_s": MAX_ROUTE_GAP_S, "nominal_rotation_s": rotation,
        "rotation_margin_s": MAX_ROUTE_GAP_S - rotation,
        "originals_per_stage": ["perf-003.jsonl", "report.json", "result.json"],
        "issues": issues,
    }
    offset = 0
    estimated = 0
    for name, duration in LONG_STAGES.items():
        # The recorder schedules one final status at the duration boundary,
        # with workload requests only on earlier ticks.
        requests = (duration + STATUS_INTERVAL_S - 1) // STATUS_INTERVAL_S
        stage = report["stages"][name]
        stage.update(offset_s=offset, nominal_status_attempts=requests + 1,
                     nominal_route_requests=requests, nominal_full_rotations=requests // count)
        if bytes_per_interval is not None:
            stage["estimated_bytes"] = (requests + 1) * bytes_per_interval
            estimated += stage["estimated_bytes"]
        offset += duration
    plan["combined_duration_s"] = offset
    if bytes_per_interval is not None:
        plan.update(bytes_per_interval=bytes_per_interval, estimated_bytes=estimated)
    if storage is not None:
        if storage.is_symlink() or not storage.is_dir():
            raise ValueError("Choose an existing local directory for the three proposed stage folders")
        occupied = []
        for name in LONG_STAGES:
            try:
                (storage / name).lstat()
            except FileNotFoundError:
                continue
            occupied.append(name)
        plan.update(free_bytes=disk_usage(storage).free, occupied_stage_paths=occupied)
        if occupied:
            issues.append("stage_paths_in_use")
        if estimated > plan["free_bytes"]:
            issues.append("estimate_exceeds_free_space")
    report["preparation"] = plan
    return report, 2 if report["pending"] or issues else 0


def check(text, runs=(), action_since=None):
    report = preflight(text)
    paths = {}
    for stage, folder in runs:
        if stage not in LONG_STAGES or stage in paths:
            raise ValueError("Use each stage at most once: 72h, 7d or 30d")
        paths[stage] = Path(folder)
    opened = parse_timestamp(action_since)
    if paths and opened is None:
        raise ValueError("Supply the recorded start of Action with a UTC offset")
    if not paths and action_since is not None:
        raise ValueError("Use --action-since with --run")
    if report["pending"]:
        for name in paths:
            report["stages"][name]["result"] = "NOT_EVALUATED"
        return report, 2
    if not paths:
        return report, 0

    report["action_since"] = action_since
    intervals = []
    for name, directory in paths.items():
        # Require a full raw replay and reconciliation of the original report
        # and completion receipt for the exact planned duration of this stage.
        result = audit(directory, False, long_stage=name)
        outcome = result["qualification"]
        start = result["replayed_gap_windows_s"]["started_at_utc"]
        finish = result.get("finished_at_utc") or result.get("last_record_at_utc")
        left, right = parse_timestamp(start), parse_timestamp(finish)
        if (left is None or right is None or not opened <= left <= right
                or (outcome == "PASS" and left == right)):
            raise ValueError(f"{name} requires dated evidence within Action")
        if outcome == "PASS":
            intervals.append((left, right))
        report["stages"][name].update(
            result=outcome, firmware=result["firmware"], started_at=start, ended_at=finish,
            recorded_duration_s=result["recorded_duration_s"], status_errors=result["status_errors"],
            failed_checks=result["failed_checks"])
    intervals.sort()
    if any(first[1] > second[0] for first, second in zip(intervals, intervals[1:])):
        raise ValueError("Overlapping runs on Board 2 cannot qualify as independent stages")
    outcomes = {stage["result"] for stage in report["stages"].values()}
    if outcomes == {"PASS"}:
        report["workload_result"] = "PASS"
        return report, 0
    if "FAIL" in outcomes:
        report["workload_result"] = "FAIL"
        return report, 1
    report["workload_result"] = "INCOMPLETE"
    return report, 2


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepare", action="store_true", help="Plan duration, route cadence and storage offline")
    parser.add_argument("--storage", type=Path, help="Check free space and proposed 72h, 7d and 30d paths")
    parser.add_argument("--bytes-per-interval", type=int, help="Estimated bytes per status plus rotating request")
    parser.add_argument("--run", nargs=2, action="append", default=[], metavar=("STAGE", "DIRECTORY"),
                        help="Audit a completed 72h, 7d or 30d recording. Repeat for other stages.")
    parser.add_argument("--action-since", help="Recorded date and time when development reached 117/117")
    args = parser.parse_args()
    if args.prepare and (args.run or args.action_since is not None):
        parser.error("--prepare cannot be combined with a recording audit")
    if not args.prepare and (args.storage is not None or args.bytes_per_interval is not None):
        parser.error("Use --prepare for storage planning")
    try:
        text = ROADMAP.read_text(encoding="utf-8")
        if args.prepare:
            report, code = prepare(text, storage=args.storage, bytes_per_interval=args.bytes_per_interval)
        else:
            report, code = check(text, args.run, args.action_since)
    except (ValueError, OSError, OverflowError) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))
    return code


if __name__ == "__main__":
    raise SystemExit(main())
