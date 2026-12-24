"""Check the Founder development gate and audit saved Board 2 Action workloads offline."""

import argparse
import json
from pathlib import Path

from audit_board2_soak import BOARD, LONG_STAGES, audit
from founder_matrix import ROADMAP, is_developed, parse_matrix
from record_soak import parse_timestamp


def preflight(text):
    matrix = parse_matrix(text)
    pending = sorted(key for key, row in matrix.items() if not is_developed(row))
    return {"scope": "founder_action_workloads", "cube_id": BOARD, "total": len(matrix),
            "developed": len(matrix) - len(pending), "pending": pending,
            "development_gate": "BLOCKED" if pending else "READY",
            "stages": {name: {"duration_s": seconds, "result": "NOT_SUBMITTED"}
                       for name, seconds in LONG_STAGES.items()},
            "workload_result": "NOT_EVALUATED"}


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
    parser.add_argument("--run", nargs=2, action="append", default=[], metavar=("STAGE", "DIRECTORY"),
                        help="Audit a completed 72h, 7d or 30d recording. Repeat for other stages.")
    parser.add_argument("--action-since", help="Recorded date and time when development reached 117/117")
    args = parser.parse_args()
    try:
        report, code = check(ROADMAP.read_text(encoding="utf-8"), args.run, args.action_since)
    except (ValueError, OSError, OverflowError) as error:
        parser.exit(2, f"{error}\n")
    print(json.dumps(report, indent=2))
    return code


if __name__ == "__main__":
    raise SystemExit(main())
